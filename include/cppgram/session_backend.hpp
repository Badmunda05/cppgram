// SPDX-License-Identifier: MIT
// CppGram stable public header — Pluggable session backend.
//
// ISessionBackend is the pure abstract interface for session persistence.
// CppGram ships one concrete backend: SqliteSessionBackend (the existing
// session table inside a SQLite file, now exposed as a swappable component).
//
// Independent design — Telethon uses MemorySession / SQLiteSession as
// separate classes; Grammers uses a Session trait. CppGram uses a plain
// abstract C++ class. No source copied.
//
// Usage:
//   auto backend = std::make_unique<SqliteSessionBackend>("session.db");
//   Client client(std::move(backend));
//
//   // Custom in-memory backend (for tests):
//   class MemoryBackend : public ISessionBackend { ... };
#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

struct sqlite3;

namespace cppgram {

// ---------------------------------------------------------------------------
// SessionData — the in-memory view of a persisted session.
// ---------------------------------------------------------------------------
struct SessionData {
    std::int32_t  dc_id      = 0;
    std::string   server_ip;
    std::int32_t  server_port = 0;
    std::vector<std::uint8_t> auth_key; ///< 256-byte MTProto auth key.
    std::int64_t  user_id    = 0;       ///< Logged-in user ID, 0 if not signed in.
    std::string   session_string;       ///< Optional Telethon-compatible base64 form.

    std::uint64_t server_salt = 0;
    std::int64_t time_offset = 0;

    bool has_auth_key() const noexcept { return auth_key.size() == 256; }
    bool is_logged_in() const noexcept { return user_id != 0; }
};

// ---------------------------------------------------------------------------
// ISessionBackend — pure abstract session storage interface.
// ---------------------------------------------------------------------------
class ISessionBackend {
public:
    virtual ~ISessionBackend() = default;

    /// Load the stored session. Returns nullopt when no session exists yet.
    [[nodiscard]] virtual std::optional<SessionData> load() = 0;

    /// Persist (create or overwrite) the full session.
    virtual void save(const SessionData& data) = 0;

    /// Erase all persisted data (logout / reset).
    virtual void clear() = 0;

    /// True if this backend can store data durably between process restarts.
    [[nodiscard]] virtual bool is_persistent() const noexcept = 0;

    /// A human-readable identifier for the backend (e.g. the file path).
    [[nodiscard]] virtual std::string description() const = 0;
};

// ---------------------------------------------------------------------------
// MemorySessionBackend — ephemeral; survives only for the process lifetime.
// Useful for unit tests and ephemeral bots.
// ---------------------------------------------------------------------------
class MemorySessionBackend final : public ISessionBackend {
public:
    MemorySessionBackend() = default;

    std::optional<SessionData> load() override {
        if (!data_) return std::nullopt;
        return *data_;
    }

    void save(const SessionData& data) override { data_ = data; }

    void clear() override { data_.reset(); }

    bool is_persistent() const noexcept override { return false; }

    std::string description() const override { return "memory"; }

private:
    std::optional<SessionData> data_;
};

// ---------------------------------------------------------------------------
// SqliteSessionBackend — durable; wraps the existing session table.
// ---------------------------------------------------------------------------
class SqliteSessionBackend final : public ISessionBackend {
public:
    /// Open (or create) the SQLite database at `path`.
    explicit SqliteSessionBackend(std::string path);
    ~SqliteSessionBackend() override;

    SqliteSessionBackend(const SqliteSessionBackend&) = delete;
    SqliteSessionBackend& operator=(const SqliteSessionBackend&) = delete;

    std::optional<SessionData> load() override;
    void save(const SessionData& data) override;
    void clear() override;

    bool is_persistent() const noexcept override { return true; }
    std::string description() const override { return path_; }

    /// Path to the SQLite file.
    const std::string& path() const noexcept { return path_; }

private:
    std::string path_;
    ::sqlite3* db_ = nullptr;

    void open_db();
    void init_schema();
};

// ---------------------------------------------------------------------------
// Factory helpers.
// ---------------------------------------------------------------------------

/// Create a SqliteSessionBackend for the given path, or a MemorySessionBackend
/// when path is empty or ":memory:".
[[nodiscard]] std::unique_ptr<ISessionBackend>
make_session_backend(const std::string& path);

} // namespace cppgram
