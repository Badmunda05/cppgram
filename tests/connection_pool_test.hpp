// SPDX-License-Identifier: MIT
#pragma once
#include "cppgram/connection_pool.hpp"
#include <atomic>
#include <future>
#include <iostream>
#include <optional>


namespace pool_checks {
using namespace std::chrono_literals;
struct Clock : std::chrono::steady_clock {
    static inline time_point current{};
    static time_point now() noexcept { return current; }
};
struct Session {
    int dc, number;
    static inline std::atomic<int> live{0};
    Session(int id, int n) : dc(id), number(n) { ++live; }
    ~Session() { --live; }
};
using Pool = cppgram::DcConnectionPool<Session, Clock>;
void check(bool ok) {
    if (!ok) throw std::runtime_error("pool assertion failed");
}
template<class E, class F> void rejects(F fn) {
    try { fn(); } catch (const E&) { return; }
    throw std::runtime_error("missing expected error");
}
void reuse_and_limits() {
    int made = 0;
    auto create = [&](int dc){ return std::make_unique<Session>(dc, ++made); };
    rejects<std::invalid_argument>([&]{ Pool bad(create, {0, 1, 1s}); });
    Pool pool(create, {2, 1, 10s});
    rejects<std::invalid_argument>([&]{ (void)pool.acquire(0); });
    check(made == 0);
    {
        auto first = pool.acquire(1);
        rejects<cppgram::PoolBusy>([&]{ (void)pool.acquire(1); });
        auto next = pool.acquire(2);
        rejects<cppgram::PoolBusy>([&]{ (void)pool.acquire(3); });
        check(first->dc == 1 && next->dc == 2 && pool.status().busy == 2);
        check(pool.close_idle() == 0);
    }
    check(pool.acquire(1)->number == 1);
    check(pool.acquire(3)->number == 3); // DC 2 was least recently used
    check(pool.acquire(1)->number == 1);
    check(pool.status().idle == 2);
    Clock::current += 9s;
    check(pool.prune() == 0);
    Clock::current += 1s;
    check(pool.prune() == 2 && Session::live == 0);
    check(pool.acquire(1)->number == 4);
    Clock::current += 11s;
    check(pool.acquire(1)->number == 5);
    check(pool.close_idle() == 1);
}
void recovery() {
    int attempts = 0;
    Pool pool([&](int dc) -> std::unique_ptr<Session> {
        if (++attempts == 1) throw std::runtime_error("simulated failure");
        if (attempts == 2) return {};
        return std::make_unique<Session>(dc, attempts);
    }, {1, 1, 30s});
    for (int i = 0; i < 2; ++i) {
        rejects<std::runtime_error>([&]{ (void)pool.acquire(1); });
        check(pool.status().busy == 0 && pool.status().idle == 0);
    }
    rejects<std::runtime_error>([&]{ auto lease = pool.acquire(1); throw std::runtime_error("lost"); });
    check(Session::live == 0);
    { auto lease = pool.acquire(1); lease.invalidate(); }
    check(pool.acquire(1)->number == 5);
}
void lifetime() {
    std::optional<Pool::Lease> lease;
    {
        Pool pool([](int dc){ return std::make_unique<Session>(dc, 1); }, {2, 2, 0ms});
        lease.emplace(pool.acquire(1));
        { auto second = pool.acquire(1); check(Session::live == 2); }
        check(Session::live == 1 && pool.status().idle == 0);
    }
    check((*lease)->dc == 1);
    lease.reset();
    check(Session::live == 0);
}
void concurrent_creation() {
    std::promise<void> started, release;
    auto gate = release.get_future().share();
    Pool pool([&](int dc) {
        if (dc == 1) { started.set_value(); gate.wait(); }
        return std::make_unique<Session>(dc, dc);
    }, {2, 1, 10s});
    auto first = std::async(std::launch::async, [&]{ return pool.acquire(1); });
    started.get_future().wait();
    rejects<cppgram::PoolBusy>([&]{ (void)pool.acquire(1); });
    auto second = pool.acquire(2);
    release.set_value();
    auto lease = first.get();
    check(lease->dc == 1 && second->dc == 2 && pool.status().busy == 2);
}
inline void run() {
    reuse_and_limits();
    recovery();
    lifetime();
    concurrent_creation();
    check(Session::live == 0);
    std::cout << "DC connection pool checks passed\n";
}
} // namespace pool_checks
