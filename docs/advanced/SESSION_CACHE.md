# Session Backend and Peer Cache

**Branch:** `advanced-client-api`

---

## Session Backend

The session backend abstraction allows swapping the persistence layer without touching
the core MTProto engine.

### Interface

```cpp
#include <cppgram/session_backend.hpp>

class ISessionBackend {
public:
    virtual std::optional<SessionData> load() = 0;
    virtual void save(const SessionData& data) = 0;
    virtual void clear() = 0;
    virtual bool is_persistent() const noexcept = 0;
    virtual std::string description() const = 0;
    virtual ~ISessionBackend() = default;
};
```

### `SessionData` Fields

```cpp
struct SessionData {
    int32_t                 dc_id        = 0;
    std::string             server_ip;
    uint16_t                server_port  = 0;
    std::vector<uint8_t>    auth_key;    // 256-byte MTProto auth key
    int64_t                 user_id      = 0;
    std::string             session_string;
};
```

### Built-in Backends

```cpp
// SQLite — durable, default for file paths
auto backend = cppgram::make_session_backend("my_account.session");

// Memory — ephemeral, useful for tests
auto backend = cppgram::make_session_backend("");
```

### Custom Backend

```cpp
class RedisBackend : public cppgram::ISessionBackend {
    std::string key_;
    RedisConnection conn_;
public:
    explicit RedisBackend(std::string key) : key_(std::move(key)) {}

    std::optional<cppgram::SessionData> load() override {
        auto json = conn_.get(key_);
        if (!json) return std::nullopt;
        return deserialize(*json);
    }
    void save(const cppgram::SessionData& d) override {
        conn_.set(key_, serialize(d));
    }
    void clear() override { conn_.del(key_); }
    bool is_persistent() const noexcept override { return true; }
    std::string description() const override { return "redis://" + key_; }
};
```

### SQLite Session Schema

```sql
CREATE TABLE IF NOT EXISTS session (
    key   TEXT PRIMARY KEY,
    value TEXT,
    blob  BLOB
);
```

Keys: `dc_id`, `server_ip`, `server_port`, `auth_key` (blob), `user_id`, `session_string`.

---

## Peer Cache

The peer cache stores `peer_id → access_hash + username + display_name` mappings in a
SQLite table, eliminating repeated `resolveUsername` or `getUsers` round-trips.

### Interface

```cpp
#include <cppgram/peer_cache.hpp>

class PeerCache {
public:
    explicit PeerCache(const std::string& db_path);

    void store(const PeerCacheEntry& entry);

    std::optional<PeerCacheEntry> lookup(int64_t peer_id) const;
    std::optional<PeerCacheEntry> lookup(const std::string& username) const;

    std::vector<PeerCacheEntry> stale_entries(std::chrono::seconds max_age) const;
    void evict_stale(std::chrono::seconds max_age);
    void clear();
    size_t size() const;
};
```

### `PeerCacheEntry` Fields

```cpp
struct PeerCacheEntry {
    int64_t     peer_id;
    int64_t     access_hash;
    std::string username;
    std::string display_name;
    int64_t     cached_at;    // Unix timestamp
};
```

### SQLite Schema

```sql
CREATE TABLE IF NOT EXISTS peer_cache (
    peer_id      INTEGER PRIMARY KEY,
    access_hash  INTEGER NOT NULL,
    username     TEXT,
    display_name TEXT,
    cached_at    INTEGER NOT NULL
);
CREATE INDEX IF NOT EXISTS idx_username ON peer_cache(username);
```

Upsert uses `ON CONFLICT(peer_id) DO UPDATE SET ...` for atomic updates.

### Via Client

```cpp
// Access the shared peer cache (backed by the same SQLite file as the session)
cppgram::PeerCache* cache = client.peer_cache(); // nullptr for memory sessions

if (cache) {
    client.cache_peer(peer_ref, "alice", "Alice Smith");
    auto e = cache->lookup("alice");
}
```

---

## Sharing a Session File

Both the session backend and peer cache can share the same SQLite file — they use
different tables (`session` and `peer_cache`), so there is no conflict.

```cpp
cppgram::ClientOptions opts;
opts.session_path = "my_account.session";
// PeerCache and SqliteSessionBackend both use this path
```
