// SPDX-License-Identifier: MIT
// CppGram — Pluggable session backend implementation.
//
// Independent implementation — not ported from Telethon or Grammers.
// See include/cppgram/session_backend.hpp for design notes.

#include "cppgram/session_backend.hpp"

#include <charconv>
#include <stdexcept>
#include <string>

#include <sqlite3.h>
#include "secure_file.h"
#include "cppgram/session_crypto.h"

namespace cppgram {

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

static void db_check(int rc, sqlite3* db, const char* ctx) {
    if (rc != SQLITE_OK && rc != SQLITE_ROW && rc != SQLITE_DONE) {
        std::string msg = db ? sqlite3_errmsg(db) : "(no db)";
        throw std::runtime_error(std::string("SqliteSessionBackend[") +
                                 ctx + "]: " + msg);
    }
}

// ---------------------------------------------------------------------------
// SqliteSessionBackend
// ---------------------------------------------------------------------------

SqliteSessionBackend::SqliteSessionBackend(std::string path)
    : path_(std::move(path)) {
    try {
        open_db();
        init_schema();
    } catch (...) {
        if (db_) sqlite3_close(db_);
        db_ = nullptr;
        throw;
    }
}

SqliteSessionBackend::~SqliteSessionBackend() {
    if (db_) {
        sqlite3_close(db_);
        db_ = nullptr;
    }
}

void SqliteSessionBackend::open_db() {
    if (path_ != ":memory:") {
        detail::ensure_private_file(path_);
        for (const char* suffix : {"-wal", "-shm", "-journal"}) {
            detail::refuse_symlink(path_ + suffix);
        }
    }

    const int rc = sqlite3_open_v2(
        path_.c_str(), &db_,
        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE |
        SQLITE_OPEN_NOFOLLOW, nullptr);

    if (rc != SQLITE_OK) {
        const std::string msg =
            db_ ? sqlite3_errmsg(db_) : "failed to open";
        if (db_) sqlite3_close(db_);
        db_ = nullptr;
        throw std::runtime_error(
            "SqliteSessionBackend: " + msg);
    }

    db_check(sqlite3_busy_timeout(db_, 5000),
             db_, "busy-timeout");
    db_check(sqlite3_exec(db_,
        "PRAGMA journal_mode=WAL; PRAGMA synchronous=FULL;",
        nullptr, nullptr, nullptr), db_, "configure");
}

void SqliteSessionBackend::init_schema() {
    const char* sql = R"SQL(
        CREATE TABLE IF NOT EXISTS session (
            key          TEXT PRIMARY KEY,
            value        BLOB NOT NULL
        );
    )SQL";
    char* err = nullptr;
    int rc = sqlite3_exec(db_, sql, nullptr, nullptr, &err);
    if (rc != SQLITE_OK) {
        std::string msg = err ? err : "unknown";
        sqlite3_free(err);
        throw std::runtime_error("SqliteSessionBackend: schema init: " + msg);
    }
}

// ---------------------------------------------------------------------------
// Helpers for key/value reads
// ---------------------------------------------------------------------------

static std::optional<std::string> get_text(sqlite3* db, const char* key) {
    const char* sql = "SELECT value FROM session WHERE key = ? LIMIT 1;";
    sqlite3_stmt* stmt = nullptr;
    db_check(sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr), db, "get_text-prepare");
    sqlite3_bind_text(stmt, 1, key, -1, SQLITE_STATIC);
    std::optional<std::string> result;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        const char* v = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
        result = v ? v : "";
    }
    sqlite3_finalize(stmt);
    return result;
}

static std::optional<std::int64_t> get_int64(sqlite3* db, const char* key) {
    auto v = get_text(db, key);
    if (!v) return std::nullopt;
    std::int64_t result = 0;
    const auto parsed = std::from_chars(
        v->data(), v->data() + v->size(), result);
    if (parsed.ec != std::errc{} ||
        parsed.ptr != v->data() + v->size()) {
        throw std::runtime_error(
            "invalid stored session integer");
    }
    return result;
}

static std::optional<std::vector<std::uint8_t>> get_blob(sqlite3* db, const char* key) {
    const char* sql = "SELECT value FROM session WHERE key = ? LIMIT 1;";
    sqlite3_stmt* stmt = nullptr;
    db_check(sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr), db, "get_blob-prepare");
    sqlite3_bind_text(stmt, 1, key, -1, SQLITE_STATIC);
    std::optional<std::vector<std::uint8_t>> result;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        const void* blob  = sqlite3_column_blob(stmt, 0);
        int         bytes = sqlite3_column_bytes(stmt, 0);
        if (blob && bytes > 0) {
            const auto* p = reinterpret_cast<const std::uint8_t*>(blob);
            result = std::vector<std::uint8_t>(p, p + bytes);
        } else if (bytes == 0 && sqlite3_column_type(stmt, 0) == SQLITE_BLOB) {
            result = std::vector<std::uint8_t>{};
        }
    }
    sqlite3_finalize(stmt);
    return result;
}

static void set_text(sqlite3* db, const char* key, const std::string& value) {
    const char* sql =
        "INSERT INTO session(key, value) VALUES(?, ?)"
        " ON CONFLICT(key) DO UPDATE SET value=excluded.value;";
    sqlite3_stmt* stmt = nullptr;
    db_check(sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr), db, "set_text-prepare");
    sqlite3_bind_text(stmt, 1, key, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 2, value.c_str(), -1, SQLITE_TRANSIENT);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    db_check(rc, db, "set_text-step");
}

static void set_blob(sqlite3* db, const char* key,
                     const std::vector<std::uint8_t>& blob) {
    const char* sql =
        "INSERT INTO session(key, value) VALUES(?, ?)"
        " ON CONFLICT(key) DO UPDATE SET value=excluded.value;";
    sqlite3_stmt* stmt = nullptr;
    db_check(sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr), db, "set_blob-prepare");
    sqlite3_bind_text(stmt, 1, key, -1, SQLITE_STATIC);
    const int bind_rc = blob.empty()
        ? sqlite3_bind_zeroblob(stmt, 2, 0)
        : sqlite3_bind_blob64(stmt, 2, blob.data(), blob.size(), SQLITE_TRANSIENT);
    if (bind_rc != SQLITE_OK) {
        sqlite3_finalize(stmt);
        db_check(bind_rc, db, "set_blob-bind");
    }
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    db_check(rc, db, "set_blob-step");
}

// ---------------------------------------------------------------------------
// SqliteSessionBackend::load / save / clear
// ---------------------------------------------------------------------------

std::optional<SessionData> SqliteSessionBackend::load() {
    auto dc_id = get_int64(db_, "dc_id");
    if (!dc_id) return std::nullopt; // No session stored yet.

    SessionData s;
    s.dc_id = static_cast<std::int32_t>(*dc_id);
    if (auto v = get_text(db_, "server_ip"))   s.server_ip   = *v;
    if (auto v = get_int64(db_, "server_port")) s.server_port = static_cast<std::int32_t>(*v);
    if (auto v = get_blob(db_, "auth_key")) {
        if (session_crypto::is_encrypted(*v)) {
            const auto passphrase = session_crypto::passphrase_from_env();
            if (!passphrase) {
                throw std::runtime_error(
                    "encrypted session requires CPPGRAM_SESSION_PASSPHRASE");
            }
            s.auth_key = session_crypto::decrypt(*passphrase, *v);
        } else {
            s.auth_key = std::move(*v);
        }
    }
    if (auto v = get_int64(db_, "user_id"))    s.user_id     = *v;
    if (auto v = get_blob(db_, "session_string")) {
        if (session_crypto::is_encrypted(*v)) {
            const auto passphrase = session_crypto::passphrase_from_env();
            if (!passphrase) {
                throw std::runtime_error(
                    "encrypted session string requires passphrase");
            }
            *v = session_crypto::decrypt(*passphrase, *v);
        }
        s.session_string.assign(v->begin(), v->end());
    }
    if (auto v = get_text(db_, "server_salt")) {
        std::uint64_t salt = 0;
        const auto result = std::from_chars(
            v->data(), v->data() + v->size(), salt);
        if (result.ec != std::errc{} ||
            result.ptr != v->data() + v->size()) {
            throw std::runtime_error("invalid stored server salt");
        }
        s.server_salt = salt;
    }
    if (auto v = get_int64(db_, "time_offset")) {
        s.time_offset = *v;
    }
    return s;
}

void SqliteSessionBackend::save(const SessionData& data) {
    db_check(sqlite3_exec(db_, "BEGIN IMMEDIATE;", nullptr, nullptr, nullptr),
             db_, "save-begin");
    try {
        const auto passphrase = session_crypto::passphrase_from_env();

        for (const char* field : {"auth_key", "session_string"}) {
            const auto previous = get_blob(db_, field);
            if (previous && session_crypto::is_encrypted(*previous)) {
                if (!passphrase) {
                    throw std::runtime_error(
                        "cannot overwrite encrypted session without passphrase");
                }
                (void)session_crypto::decrypt(*passphrase, *previous);
            }
        }

        set_text(db_, "dc_id", std::to_string(data.dc_id));
        set_text(db_, "server_ip", data.server_ip);
        set_text(db_, "server_port", std::to_string(data.server_port));
        auto stored_key = data.auth_key;
        if (passphrase) {
            stored_key = session_crypto::encrypt(*passphrase, stored_key);
        }
        set_blob(db_, "auth_key", stored_key);
        set_text(db_, "user_id", std::to_string(data.user_id));
        std::vector<std::uint8_t> stored_string(
            data.session_string.begin(), data.session_string.end());
        if (passphrase && !stored_string.empty()) {
            stored_string = session_crypto::encrypt(
                *passphrase, stored_string);
        }
        set_blob(db_, "session_string", stored_string);
        set_text(db_, "server_salt", std::to_string(data.server_salt));
        set_text(db_, "time_offset", std::to_string(data.time_offset));


        db_check(sqlite3_exec(db_, "COMMIT;", nullptr, nullptr, nullptr),
                 db_, "save-commit");
    } catch (...) {
        sqlite3_exec(db_, "ROLLBACK;", nullptr, nullptr, nullptr);
        throw;
    }
}

void SqliteSessionBackend::clear() {
    db_check(sqlite3_exec(db_, "DELETE FROM session;", nullptr, nullptr, nullptr),
             db_, "clear");
}

// ---------------------------------------------------------------------------
// Factory
// ---------------------------------------------------------------------------

std::unique_ptr<ISessionBackend> make_session_backend(const std::string& path) {
    if (path.empty() || path == ":memory:") {
        return std::make_unique<MemorySessionBackend>();
    }
    return std::make_unique<SqliteSessionBackend>(path);
}

} // namespace cppgram
