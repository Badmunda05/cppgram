// SPDX-License-Identifier: MIT
#pragma once

#include "cppgram/client.h"

#include <exception>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace cppgram {

struct AccountStatus {
    std::string name;
    bool active;
    bool initialized;
    bool connected;
    std::optional<AuthState> auth;
};

// Single-owner synchronous registry. Finish outstanding work before changing
// connections. Do not mutate the registry from a Client callback.
class AccountManager {
    struct Entry {
        ClientOptions options;
        std::filesystem::path file;
        std::unique_ptr<Client> client;
    };
    std::map<std::string, Entry> entries_;
    Entry* active_ = nullptr;

    static std::filesystem::path session_file(ClientOptions& options) {
        namespace fs = std::filesystem;
        if (options.session_backend) {
            auto* db = dynamic_cast<SqliteSessionBackend*>(options.session_backend.get());
            if (!db || db->path() == ":memory:" || db->path().empty()) return {};
            return fs::weakly_canonical(fs::absolute(db->path()));
        }
        if (options.session_path.empty()) throw std::invalid_argument("missing session path");
        const auto path = fs::absolute(options.session_path);
        // Anchor relative paths before lazy creation. Preserve the original suffix
        // because the client chooses SQLite based on the file extension.
        options.session_path = path.string();
        return fs::weakly_canonical(path);
    }

    static bool same_file(const std::filesystem::path& a, const std::filesystem::path& b) {
        if (a.empty() || b.empty()) return false;
        if (a == b) return true;
        return std::filesystem::exists(a) && std::filesystem::exists(b) && std::filesystem::equivalent(a, b);
    }

    static Client& materialize(Entry& entry) {
        if (!entry.client) entry.client = std::make_unique<Client>(entry.options);
        return *entry.client;
    }

public:
    AccountManager() = default;
    AccountManager(const AccountManager&) = delete;
    AccountManager& operator=(const AccountManager&) = delete;

    void add(std::string name, ClientOptions options) {
        if (name.empty() || entries_.contains(name)) throw std::invalid_argument("empty or duplicate account name");
        auto file = session_file(options);
        for (const auto& item : entries_) {
            const auto& other = item.second;
            if ((options.session_backend && options.session_backend == other.options.session_backend) ||
                (!options.session_string.empty() && options.session_string == other.options.session_string) ||
                same_file(file, other.file))
                throw std::invalid_argument("account session already registered");
        }
        entries_.emplace(std::move(name), Entry{std::move(options), std::move(file), nullptr});
    }

    [[nodiscard]] std::size_t size() const noexcept { return entries_.size(); }
    [[nodiscard]] bool contains(const std::string& name) const { return entries_.contains(name); }

    // Obtain a client to configure handlers before connecting. Does not change selection.
    Client& client(const std::string& name) { return materialize(entries_.at(name)); }

    // Connect independently. Authorization is a separate Client operation.
    Client& connect(const std::string& name) {
        auto& c = client(name);
        if (!c.is_connected()) c.connect();
        return c;
    }

    // Commit the selection only after connect succeeds. Other accounts stay online.
    Client& select(const std::string& name) {
        auto& entry = entries_.at(name);
        auto& c = connect(name);
        active_ = &entry;
        return c;
    }

    Client& active() {
        if (!active_) throw std::logic_error("no selected account");
        return *active_->client;
    }

    [[nodiscard]] AccountStatus status(const std::string& name) const {
        const auto& entry = entries_.at(name);
        const auto* c = entry.client.get();
        return {name, active_ == &entry, c != nullptr, c && c->is_connected(),
                c ? std::optional<AuthState>(c->auth_state()) : std::nullopt};
    }

    [[nodiscard]] std::vector<AccountStatus> list() const {
        std::vector<AccountStatus> result;
        result.reserve(size());
        for (const auto& item : entries_) result.push_back(status(item.first));
        return result;
    }

    void disconnect(const std::string& name) {
        auto& entry = entries_.at(name);
        if (active_ == &entry) active_ = nullptr;
        if (entry.client && entry.client->is_connected()) entry.client->disconnect();
    }

    void disconnect_all() {
        std::exception_ptr first;
        for (const auto& item : entries_) {
            try { disconnect(item.first); }
            catch (...) { if (!first) first = std::current_exception(); }
        }
        if (first) std::rethrow_exception(first);
    }

    // Releases client resources and handlers, retaining registration and saved session.
    void unload(const std::string& name) {
        disconnect(name);
        entries_.at(name).client.reset();
    }

    // Client destruction closes connections. Never log out or erase saved sessions.
    bool remove(const std::string& name) {
        auto it = entries_.find(name);
        if (it == entries_.end()) return false;
        if (active_ == &it->second) active_ = nullptr;
        entries_.erase(it);
        return true;
    }
};
} // namespace cppgram
