// SPDX-License-Identifier: MIT
#pragma once
#include <chrono>
#include <cstdint>
#include <exception>
#include <functional>
#include <list>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <utility>

namespace cppgram {

struct PoolOptions {
    std::size_t max_total = 4;
    std::size_t max_per_dc = 2;
    std::chrono::milliseconds idle_timeout = std::chrono::seconds(60);
};

struct PoolStatus {
    std::size_t idle = 0;
    std::size_t busy = 0; // includes reserved slots during creation
};

struct PoolBusy : std::runtime_error {
    PoolBusy() : std::runtime_error("no free DC connection slot") {}
};

// Scope one pool to one account and transport configuration. The factory may
// be called concurrently. A lease gives exclusive access to a single session.
template<class Session, class Clock = std::chrono::steady_clock>
class DcConnectionPool {
    using Factory = std::function<std::unique_ptr<Session>(std::int32_t)>;
    struct Slot {
        std::int32_t dc;
        std::unique_ptr<Session> session;
        typename Clock::time_point released{};
        bool busy = true;
        explicit Slot(std::int32_t id) : dc(id) {}
    };
    using Slots = std::list<Slot>;
    using Iterator = typename Slots::iterator;
    struct State {
        Factory create;
        PoolOptions options;
        std::mutex mutex;
        bool closing = false;
        Slots slots; // idle entries ordered oldest to newest
        State(Factory f, PoolOptions o) : create(std::move(f)), options(o) {}
        void collect(Slots& retired, bool all) {
            auto now = Clock::now();
            for (auto i = slots.begin(); i != slots.end();) {
                auto current = i++;
                if (!current->busy && (all || now - current->released >= options.idle_timeout))
                    retired.splice(retired.end(), slots, current);
            }
        }
    };
    std::shared_ptr<State> state_;

public:
    class Lease {
        friend class DcConnectionPool;
        std::shared_ptr<State> state_;
        Iterator slot_;
        int exceptions_ = std::uncaught_exceptions();
        bool invalid_ = false;
        bool reused_;
        Lease(std::shared_ptr<State> state, Iterator slot, bool reused = false)
            : state_(std::move(state)), slot_(slot), reused_(reused) {}
    public:
        Lease(const Lease&) = delete;
        Lease& operator=(const Lease&) = delete;
        Lease(Lease&&) noexcept = default;
        Session& operator*() const { return *slot_->session; }
        Session* operator->() const { return slot_->session.get(); }
        bool reused() const noexcept { return reused_; }
        void invalidate() noexcept { invalid_ = true; }
        ~Lease() {
            if (!state_) return;
            Slots retired;
            std::lock_guard lock(state_->mutex);
            if (state_->closing || invalid_ || std::uncaught_exceptions() > exceptions_ || state_->options.idle_timeout.count() == 0) {
                retired.splice(retired.end(), state_->slots, slot_);
            } else {
                slot_->busy = false;
                slot_->released = Clock::now();
                state_->slots.splice(state_->slots.end(), state_->slots, slot_);
            }
            // retired sessions are destroyed after releasing the mutex.
        }
    };

    explicit DcConnectionPool(Factory create, PoolOptions options = {})
        : state_(std::make_shared<State>(std::move(create), options)) {
        if (!state_->create || !options.max_total || !options.max_per_dc || options.idle_timeout.count() < 0)
            throw std::invalid_argument("invalid connection pool settings");
    }
    ~DcConnectionPool() {
        Slots retired;
        std::lock_guard lock(state_->mutex);
        state_->closing = true;
        state_->collect(retired, true);
    }
    DcConnectionPool(const DcConnectionPool&) = delete;
    DcConnectionPool& operator=(const DcConnectionPool&) = delete;

    [[nodiscard]] Lease acquire(std::int32_t dc) {
        if (dc <= 0) throw std::invalid_argument("invalid DC");
        auto& s = *state_;
        Slots retired;
        std::unique_lock lock(s.mutex);
        s.collect(retired, false);
        auto oldest = s.slots.end();
        auto reuse = s.slots.end();
        std::size_t count = 0;
        for (auto i = s.slots.begin(); i != s.slots.end(); ++i) {
            if (!i->busy && oldest == s.slots.end()) oldest = i;
            if (i->dc == dc) {
                ++count;
                if (!i->busy) reuse = i;
            }
        }
        if (reuse != s.slots.end()) {
            reuse->busy = true;
            return Lease(state_, reuse, true);
        }
        if (count >= s.options.max_per_dc) throw PoolBusy();
        if (s.slots.size() >= s.options.max_total) {
            if (oldest == s.slots.end()) throw PoolBusy();
            retired.splice(retired.end(), s.slots, oldest);
        }
        auto slot = s.slots.emplace(s.slots.end(), dc);
        Lease lease(state_, slot);
        lock.unlock();
        retired.clear();
        // Factory work never holds the pool mutex. A throw unwinds the lease
        // and discards its reservation, including a partially created session.
        slot->session = s.create(dc);
        if (!slot->session) throw std::runtime_error("session factory returned null");
        return lease;
    }

    std::size_t prune() { return collect(false); }
    std::size_t close_idle() { return collect(true); }
    [[nodiscard]] PoolStatus status() const {
        std::lock_guard lock(state_->mutex);
        PoolStatus out;
        for (const auto& slot : state_->slots) {
            if (slot.busy) ++out.busy;
            else ++out.idle;
        }
        return out;
    }

private:
    std::size_t collect(bool all) {
        Slots retired;
        std::lock_guard lock(state_->mutex);
        state_->collect(retired, all);
        return retired.size();
    }
};
} // namespace cppgram
