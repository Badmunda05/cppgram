// SPDX-License-Identifier: MIT
// CppGram — Persistent peer cache implementation.
//
// Independent implementation — no source copied from Telethon or Grammers.
// See include/cppgram/peer_cache.hpp for design notes.

#include "cppgram/peer_cache.hpp"

#include "secure_file.h"
#include <chrono>
#include <ctime>
#include <stdexcept>
#include <string>

#include <sqlite3.h>

namespace cppgram {

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

static void check(int rc, const char* context) {
    if (rc != SQLITE_OK && rc != SQLITE_ROW && rc != SQLITE_DONE) {
        throw std::runtime_error(std::string("PeerCache SQLite error in ") +
                                 context + ": " + std::to_string(rc));
    }
}

static std::int64_t now_unix() {
    return static_cast<std::int64_t>(
        std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::system_clock::now().time_since_epoch()).count());
}

// ---------------------------------------------------------------------------
// Constructor / destructor
// ---------------------------------------------------------------------------

PeerCache::PeerCache(const std::string& db_path) {
    if (db_path != ":memory:") {
        detail::ensure_private_file(db_path);
        for (const auto* suffix : {"-wal", "-shm", "-journal"})
            detail::refuse_symlink(db_path + suffix);
    }
    int rc = sqlite3_open_v2(db_path.c_str(), &db_,
        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_NOFOLLOW |
        SQLITE_OPEN_FULLMUTEX, nullptr);
    if (rc != SQLITE_OK) {
        const std::string msg = db_ ? sqlite3_errmsg(db_) : "failed to open";
        sqlite3_close(db_);
        db_ = nullptr;
        throw std::runtime_error("PeerCache: cannot open DB at " + db_path +
                                 ": " + msg);
    }
    owns_db_ = true;
    try {
        check(sqlite3_busy_timeout(db_, 5000), "busy-timeout");
        init_schema();
    } catch (...) {
        sqlite3_close(db_);
        db_ = nullptr;
        throw;
    }
}

PeerCache::~PeerCache() {
    if (db_ && owns_db_) {
        sqlite3_close(db_);
        db_ = nullptr;
    }
}

// ---------------------------------------------------------------------------
// init_schema
// ---------------------------------------------------------------------------

void PeerCache::init_schema() {
    check(sqlite3_exec(db_, "BEGIN IMMEDIATE", nullptr, nullptr, nullptr), "schema-begin");
    try {
    sqlite3_stmt* info = nullptr;
    check(sqlite3_prepare_v2(db_, "PRAGMA table_info(peer_cache)", -1, &info, nullptr), "schema-info");
    bool legacy = false;
    int rc_info;
    while ((rc_info = sqlite3_step(info)) == SQLITE_ROW) {
        const auto* name = reinterpret_cast<const char*>(sqlite3_column_text(info, 1));
        if (name && std::string(name) == "kind") legacy = sqlite3_column_int(info, 5) == 0;
    }
    sqlite3_finalize(info);
    check(rc_info, "schema-info-step");
    if (legacy) check(sqlite3_exec(db_, "ALTER TABLE peer_cache RENAME TO peer_cache_legacy; DROP INDEX IF EXISTS idx_peer_cache_username;", nullptr, nullptr, nullptr), "schema-rename");
    const char* sql = R"SQL(
        CREATE TABLE IF NOT EXISTS peer_cache (
            peer_id      INTEGER NOT NULL,
            kind         INTEGER NOT NULL,          -- 0=User, 1=Chat, 2=Channel
            access_hash  INTEGER NOT NULL DEFAULT 0,
            has_hash     INTEGER NOT NULL DEFAULT 0,
            username     TEXT    NOT NULL DEFAULT '',
            display_name TEXT    NOT NULL DEFAULT '',
            cached_at    INTEGER NOT NULL DEFAULT 0,
            PRIMARY KEY(peer_id, kind)
        );
        CREATE INDEX IF NOT EXISTS idx_peer_cache_username ON peer_cache(username);
    )SQL";

    char* err = nullptr;
    int rc = sqlite3_exec(db_, sql, nullptr, nullptr, &err);
    if (rc != SQLITE_OK) {
        std::string msg = err ? err : "unknown";
        sqlite3_free(err);
        throw std::runtime_error("PeerCache: schema init failed: " + msg);
    }
    if (legacy) check(sqlite3_exec(db_, "INSERT INTO peer_cache SELECT * FROM peer_cache_legacy; DROP TABLE peer_cache_legacy;", nullptr, nullptr, nullptr), "schema-copy");
    check(sqlite3_exec(db_, "COMMIT", nullptr, nullptr, nullptr), "schema-commit");
    } catch (...) {
        sqlite3_exec(db_, "ROLLBACK", nullptr, nullptr, nullptr);
        throw;
    }
}

// ---------------------------------------------------------------------------
// store
// ---------------------------------------------------------------------------

void PeerCache::store(const PeerCacheEntry& entry) {
    const char* sql = R"SQL(
        INSERT INTO peer_cache(peer_id, kind, access_hash, has_hash, username, display_name, cached_at)
        VALUES (?, ?, ?, ?, ?, ?, ?)
        ON CONFLICT(peer_id, kind) DO UPDATE SET
            access_hash  = CASE WHEN excluded.has_hash OR NOT peer_cache.has_hash THEN excluded.access_hash ELSE peer_cache.access_hash END,
            has_hash     = MAX(peer_cache.has_hash, excluded.has_hash),
            username     = COALESCE(NULLIF(excluded.username, ''), peer_cache.username),
            display_name = COALESCE(NULLIF(excluded.display_name, ''), peer_cache.display_name),
            cached_at    = excluded.cached_at;
    )SQL";

    sqlite3_stmt* stmt = nullptr;
    check(sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr), "store-prepare");

    std::int64_t cached_at = entry.cached_at != 0 ? entry.cached_at : now_unix();

    sqlite3_bind_int64(stmt, 1, entry.peer.id);
    sqlite3_bind_int  (stmt, 2, static_cast<int>(entry.peer.kind));
    sqlite3_bind_int64(stmt, 3, entry.peer.access_hash);
    sqlite3_bind_int  (stmt, 4, entry.peer.has_access_hash ? 1 : 0);
    sqlite3_bind_text (stmt, 5, entry.username.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text (stmt, 6, entry.display_name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(stmt, 7, cached_at);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        check(rc, "store-step");
    }
}

void PeerCache::store(const PeerRef& peer, const std::string& display_name) {
    store(PeerCacheEntry{peer, {}, display_name, now_unix()});
}

void PeerCache::store(const PeerRef& peer,
                       const std::string& username,
                       const std::string& display_name) {
    store(PeerCacheEntry{peer, username, display_name, now_unix()});
}

// ---------------------------------------------------------------------------
// lookup helpers
// ---------------------------------------------------------------------------

static PeerCacheEntry stmt_to_entry(sqlite3_stmt* stmt) {
    PeerCacheEntry e;
    e.peer.id              = sqlite3_column_int64(stmt, 0);
    e.peer.kind            = static_cast<PeerKind>(sqlite3_column_int(stmt, 1));
    e.peer.access_hash     = sqlite3_column_int64(stmt, 2);
    e.peer.has_access_hash = sqlite3_column_int(stmt, 3) != 0;
    if (const char* u = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4)))
        e.username = u;
    if (const char* d = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 5)))
        e.display_name = d;
    e.cached_at = sqlite3_column_int64(stmt, 6);
    return e;
}

std::optional<PeerCacheEntry> PeerCache::lookup(std::int64_t peer_id) const {
    const char* sql =
        "SELECT peer_id, kind, access_hash, has_hash, username, display_name, cached_at "
        "FROM peer_cache WHERE peer_id = ? AND (SELECT COUNT(*) FROM peer_cache WHERE peer_id = ?1) = 1;";
    sqlite3_stmt* stmt = nullptr;
    check(sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr), "lookup-id-prepare");
    sqlite3_bind_int64(stmt, 1, peer_id);

    std::optional<PeerCacheEntry> result;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        result = stmt_to_entry(stmt);
    }
    sqlite3_finalize(stmt);
    return result;
}

std::optional<PeerCacheEntry> PeerCache::lookup(PeerKind kind, std::int64_t peer_id) const {
    sqlite3_stmt* stmt = nullptr;
    check(sqlite3_prepare_v2(db_, "SELECT peer_id, kind, access_hash, has_hash, username, display_name, cached_at FROM peer_cache WHERE peer_id=? AND kind=?", -1, &stmt, nullptr), "lookup-kind");
    sqlite3_bind_int64(stmt, 1, peer_id);
    sqlite3_bind_int(stmt, 2, static_cast<int>(kind));
    std::optional<PeerCacheEntry> result;
    const int rc = sqlite3_step(stmt);
    if (rc == SQLITE_ROW) result = stmt_to_entry(stmt);
    sqlite3_finalize(stmt);
    check(rc, "lookup-kind-step");
    return result;
}

std::optional<PeerCacheEntry> PeerCache::lookup(const std::string& username) const {
    const char* sql =
        "SELECT peer_id, kind, access_hash, has_hash, username, display_name, cached_at "
        "FROM peer_cache WHERE username = ? COLLATE NOCASE AND username <> '' ORDER BY cached_at DESC, peer_id, kind LIMIT 1;";
    sqlite3_stmt* stmt = nullptr;
    check(sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr), "lookup-name-prepare");
    const auto name = username.starts_with("@") ? username.substr(1) : username;
    sqlite3_bind_text(stmt, 1, name.c_str(), -1, SQLITE_TRANSIENT);

    std::optional<PeerCacheEntry> result;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        result = stmt_to_entry(stmt);
    }
    sqlite3_finalize(stmt);
    return result;
}

// ---------------------------------------------------------------------------
// stale_entries / evict_stale
// ---------------------------------------------------------------------------

std::vector<PeerCacheEntry> PeerCache::stale_entries(std::chrono::seconds max_age) const {
    std::int64_t cutoff = now_unix() - static_cast<std::int64_t>(max_age.count());
    const char* sql =
        "SELECT peer_id, kind, access_hash, has_hash, username, display_name, cached_at "
        "FROM peer_cache WHERE cached_at < ?;";
    sqlite3_stmt* stmt = nullptr;
    check(sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr), "stale-prepare");
    sqlite3_bind_int64(stmt, 1, cutoff);

    std::vector<PeerCacheEntry> result;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        result.push_back(stmt_to_entry(stmt));
    }
    sqlite3_finalize(stmt);
    return result;
}

void PeerCache::evict_stale(std::chrono::seconds max_age) {
    std::int64_t cutoff = now_unix() - static_cast<std::int64_t>(max_age.count());
    const char* sql = "DELETE FROM peer_cache WHERE cached_at < ?;";
    sqlite3_stmt* stmt = nullptr;
    check(sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr), "evict-prepare");
    sqlite3_bind_int64(stmt, 1, cutoff);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) check(rc, "evict-step");
}

// ---------------------------------------------------------------------------
// clear / size
// ---------------------------------------------------------------------------

void PeerCache::clear() {
    char* err = nullptr;
    int rc = sqlite3_exec(db_, "DELETE FROM peer_cache;", nullptr, nullptr, &err);
    if (rc != SQLITE_OK) {
        std::string msg = err ? err : "unknown";
        sqlite3_free(err);
        throw std::runtime_error("PeerCache::clear failed: " + msg);
    }
}

std::size_t PeerCache::size() const {
    const char* sql = "SELECT COUNT(*) FROM peer_cache;";
    sqlite3_stmt* stmt = nullptr;
    check(sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr), "size-prepare");
    std::size_t count = 0;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        count = static_cast<std::size_t>(sqlite3_column_int64(stmt, 0));
    }
    sqlite3_finalize(stmt);
    return count;
}

PeerCacheEntry PeerCache::row_to_entry(sqlite3* /*db*/, void* /*stmt*/) {
    // Not used externally; left as a placeholder for future extension.
    return {};
}

} // namespace cppgram
