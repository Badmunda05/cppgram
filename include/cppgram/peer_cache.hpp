// SPDX-License-Identifier: MIT
// CppGram stable public header — Persistent peer cache.
//
// PeerCache stores mappings from Telegram peer identifiers (user_id,
// chat_id, channel_id) to their PeerRef (kind + access_hash + username).
// The cache is backed by a SQLite table inside the same database that holds
// the session key, so it survives process restarts.
//
// Independent design — no source copied from Telethon or Grammers.
// Telethon keeps an in-memory entity cache; Grammers keeps access_hash in
// session. CppGram unifies both into a single SQLite-backed PeerCache.
//
// Usage:
//   PeerCache cache(db_path);           // shared across Client instances
//   cache.store(peer, "alice");         // insert or update
//   auto ref = cache.lookup("alice");   // find by username
//   auto ref2 = cache.lookup(123456);   // find by numeric id
#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "cppgram/types.h"

// Forward-declare sqlite3 to avoid pulling in the full header.
struct sqlite3;

namespace cppgram {

// ---------------------------------------------------------------------------
// PeerCacheEntry — one row in the peer cache table.
// ---------------------------------------------------------------------------
struct PeerCacheEntry {
    PeerRef     peer;
    std::string username;        ///< Without @; empty if unknown.
    std::string display_name;    ///< First name, group title, etc.
    std::int64_t cached_at = 0;  ///< Unix timestamp (seconds) when stored.

    bool valid() const noexcept { return peer.id != 0; }
};

// ---------------------------------------------------------------------------
// PeerCache — SQLite-backed peer id/access_hash/username cache.
// ---------------------------------------------------------------------------
class PeerCache {
public:
    /// Open (or create) the peer cache table inside the SQLite database at
    /// `db_path`. Throws `std::runtime_error` on failure.
    explicit PeerCache(const std::string& db_path);

    PeerCache(const PeerCache&) = delete;
    PeerCache& operator=(const PeerCache&) = delete;
    ~PeerCache();

    // -------------------------------------------------------------------------
    // Write
    // -------------------------------------------------------------------------

    /// Insert or update a peer entry.
    void store(const PeerCacheEntry& entry);

    /// Convenience: store a peer without a username.
    void store(const PeerRef& peer,
               const std::string& display_name = "");

    /// Convenience: store a peer with a username.
    void store(const PeerRef& peer,
               const std::string& username,
               const std::string& display_name);

    // -------------------------------------------------------------------------
    // Read
    // -------------------------------------------------------------------------

    /// Look up a peer by its numeric Telegram ID. Returns nullopt if missing or ambiguous.
    std::optional<PeerCacheEntry> lookup(std::int64_t peer_id) const;
    std::optional<PeerCacheEntry> lookup(PeerKind kind, std::int64_t peer_id) const;

    /// Look up a peer by username (without @). Returns nullopt if not found.
    std::optional<PeerCacheEntry> lookup(const std::string& username) const;

    /// Return all entries whose cached_at timestamp is older than `max_age`.
    std::vector<PeerCacheEntry> stale_entries(std::chrono::seconds max_age) const;

    // -------------------------------------------------------------------------
    // Maintenance
    // -------------------------------------------------------------------------

    /// Remove all entries older than `max_age`.
    void evict_stale(std::chrono::seconds max_age);

    /// Remove all entries.
    void clear();

    /// Total number of cached peers.
    std::size_t size() const;

private:
    sqlite3*    db_        = nullptr;
    bool        owns_db_   = false; ///< True when PeerCache opened the DB itself.

    void init_schema();
    static PeerCacheEntry row_to_entry(sqlite3* db, void* stmt);
};

} // namespace cppgram
