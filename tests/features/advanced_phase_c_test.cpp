// SPDX-License-Identifier: MIT
// Phase C regression tests: PeerCache, session backends, StreamDownload.
// Pure offline — no network, no Telegram, no Client.
// SQLite tests use an in-memory DB (:memory:) for isolation.
#include <gtest/gtest.h>
#include <cstdlib>
#include <sys/stat.h>
#include <unistd.h>
#include "cppgram/session_crypto.h"

#include <chrono>
#include <filesystem>
#include <random>
#include <stdexcept>
#include <sqlite3.h>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "cppgram/peer_cache.hpp"
#include "cppgram/session_backend.hpp"
#include "cppgram/stream.hpp"
#include "cppgram/types.h"

using namespace cppgram;
using namespace std::chrono_literals;

// ---------------------------------------------------------------------------
// PeerCache — in-memory SQLite
// ---------------------------------------------------------------------------

TEST(PhaseC_PeerCache, StoreAndLookupById) {
    PeerCache cache(":memory:");
    PeerRef peer;
    peer.id = 123456;
    peer.kind = PeerKind::User;
    peer.access_hash = 0xDEADBEEF;
    peer.has_access_hash = true;

    cache.store(peer, "alice", "Alice Smith");

    auto result = cache.lookup(123456);
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->peer.id, 123456);
    EXPECT_EQ(result->peer.access_hash, 0xDEADBEEF);
    EXPECT_EQ(result->username, "alice");
    EXPECT_EQ(result->display_name, "Alice Smith");
}

TEST(PhaseC_PeerCache, StoreAndLookupByUsername) {
    PeerCache cache(":memory:");
    PeerRef peer;
    peer.id = 999;
    peer.kind = PeerKind::Channel;
    cache.store(peer, "mychannel", "My Channel");

    auto result = cache.lookup("mychannel");
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->peer.id, 999);
    EXPECT_EQ(result->display_name, "My Channel");
}

TEST(PhaseC_PeerCache, LookupMissing_ReturnsNullopt) {
    PeerCache cache(":memory:");
    EXPECT_FALSE(cache.lookup(0).has_value());
    EXPECT_FALSE(cache.lookup("nobody").has_value());
}

TEST(PhaseC_PeerCache, Upsert_UpdatesExisting) {
    PeerCache cache(":memory:");
    PeerRef peer;
    peer.id = 1;
    cache.store(peer, "old_name", "Old");
    peer.access_hash = 42;
    cache.store(peer, "new_name", "New");

    auto r = cache.lookup(1);
    ASSERT_TRUE(r.has_value());
    EXPECT_EQ(r->username, "new_name");
    EXPECT_EQ(r->peer.access_hash, 42);
}

TEST(PhaseC_PeerCache, Size_ReflectsStoredCount) {
    PeerCache cache(":memory:");
    EXPECT_EQ(cache.size(), 0u);
    PeerRef p1, p2;
    p1.id = 1; p2.id = 2;
    cache.store(p1);
    cache.store(p2);
    EXPECT_EQ(cache.size(), 2u);
}

TEST(PhaseC_PeerCache, Clear_RemovesAll) {
    PeerCache cache(":memory:");
    PeerRef p; p.id = 7;
    cache.store(p);
    EXPECT_EQ(cache.size(), 1u);
    cache.clear();
    EXPECT_EQ(cache.size(), 0u);
}

TEST(PhaseC_PeerCache, EvictStale_RemovesOldEntries) {
    PeerCache cache(":memory:");
    // Store one entry with a manually set cached_at in the distant past.
    PeerCacheEntry old_entry;
    old_entry.peer.id = 10;
    old_entry.cached_at = 1; // Unix timestamp 1 → ancient
    cache.store(old_entry);

    PeerRef fresh; fresh.id = 20;
    cache.store(fresh); // cached_at = now

    EXPECT_EQ(cache.size(), 2u);
    cache.evict_stale(1s); // Evict anything older than 1 second from now
    // The old entry (cached_at=1) is older than 1s ago — should be evicted.
    EXPECT_EQ(cache.size(), 1u);
    EXPECT_FALSE(cache.lookup(10).has_value());
    EXPECT_TRUE(cache.lookup(20).has_value());
}

// ---------------------------------------------------------------------------
// MemorySessionBackend
// ---------------------------------------------------------------------------

TEST(PhaseC_SessionBackend, Memory_LoadEmpty) {
    MemorySessionBackend b;
    EXPECT_FALSE(b.load().has_value());
    EXPECT_FALSE(b.is_persistent());
}

TEST(PhaseC_SessionBackend, Memory_SaveAndLoad) {
    MemorySessionBackend b;
    SessionData s;
    s.dc_id = 2;
    s.server_ip = "149.154.167.51";
    s.server_port = 443;
    s.auth_key.assign(256, 0xAB);
    s.user_id = 42;
    b.save(s);

    auto loaded = b.load();
    ASSERT_TRUE(loaded.has_value());
    EXPECT_EQ(loaded->dc_id, 2);
    EXPECT_EQ(loaded->server_ip, "149.154.167.51");
    EXPECT_EQ(loaded->user_id, 42);
    ASSERT_EQ(loaded->auth_key.size(), 256u);
    EXPECT_EQ(loaded->auth_key[0], 0xAB);
}

TEST(PhaseC_SessionBackend, Memory_Clear_MakesLoadEmpty) {
    MemorySessionBackend b;
    SessionData s; s.dc_id = 1; b.save(s);
    b.clear();
    EXPECT_FALSE(b.load().has_value());
}

// ---------------------------------------------------------------------------
// SqliteSessionBackend — in-memory SQLite
// ---------------------------------------------------------------------------

TEST(PhaseC_SessionBackend, Sqlite_Memory_SaveAndLoad) {
    SqliteSessionBackend b(":memory:");
    EXPECT_TRUE(b.is_persistent()); // ":memory:" treated as persistent for the class

    SessionData s;
    s.dc_id      = 4;
    s.server_ip  = "10.0.0.1";
    s.server_port = 80;
    s.auth_key.assign(256, 0x55);
    s.user_id    = 7;
    b.save(s);

    auto loaded = b.load();
    ASSERT_TRUE(loaded.has_value());
    EXPECT_EQ(loaded->dc_id, 4);
    EXPECT_EQ(loaded->user_id, 7);
    EXPECT_EQ(loaded->auth_key.size(), 256u);
    EXPECT_EQ(loaded->auth_key[128], 0x55);
}

TEST(PhaseC_SessionBackend, Sqlite_Memory_Clear) {
    SqliteSessionBackend b(":memory:");
    SessionData s; s.dc_id = 1; b.save(s);
    b.clear();
    EXPECT_FALSE(b.load().has_value());
}

// ---------------------------------------------------------------------------
// make_session_backend factory
// ---------------------------------------------------------------------------

TEST(PhaseC_SessionBackend, Factory_EmptyPath_ReturnsMemory) {
    auto b = make_session_backend("");
    EXPECT_FALSE(b->is_persistent());
}

TEST(PhaseC_SessionBackend, Factory_ColonMemory_ReturnsMemory) {
    auto b = make_session_backend(":memory:");
    EXPECT_FALSE(b->is_persistent());
}

// ---------------------------------------------------------------------------
// StreamDownload — offline fetcher tests
// ---------------------------------------------------------------------------

TEST(PhaseC_StreamDownload, EmptyFetcher_ProducesNoChunks) {
    StreamDownload sd([](std::int64_t) -> DownloadChunk {
        return {{}, true}; // immediate EOF
    });
    auto all = sd.read_all();
    EXPECT_TRUE(all.empty());
}

TEST(PhaseC_StreamDownload, SingleChunk_ReadAll) {
    std::vector<std::uint8_t> expected = {0x01, 0x02, 0x03};
    bool called = false;
    StreamDownload sd([&called, expected](std::int64_t offset) -> DownloadChunk {
        if (offset == 0 && !called) {
            called = true;
            return {expected, true};
        }
        return {{}, true};
    });
    auto result = sd.read_all();
    EXPECT_EQ(result, expected);
}

TEST(PhaseC_StreamDownload, MultipleChunks_ReadAll) {
    // Simulates a 3-chunk file.
    auto fetcher = [](std::int64_t offset) -> DownloadChunk {
        if (offset == 0)   return {{1, 2, 3}, false};
        if (offset == 3)   return {{4, 5, 6}, false};
        if (offset == 6)   return {{7, 8, 9}, true};
        return {{}, true};
    };
    StreamDownload sd(fetcher);
    auto result = sd.read_all();
    EXPECT_EQ(result, (std::vector<std::uint8_t>{1, 2, 3, 4, 5, 6, 7, 8, 9}));
}

TEST(PhaseC_StreamDownload, TotalSize_ReportedCorrectly) {
    StreamDownload sd([](std::int64_t) -> DownloadChunk { return {{}, true}; },
                      /*total_size=*/1024, /*chunk_size=*/512);
    EXPECT_EQ(sd.total_size(), 1024);
    EXPECT_EQ(sd.chunk_size(), 512u);
}

TEST(PhaseC_StreamDownload, IteratorSentinel_EqualAtEnd) {
    StreamDownload sd([](std::int64_t) -> DownloadChunk { return {{}, true}; });
    EXPECT_EQ(sd.begin(), sd.end());
}

// ---------------------------------------------------------------------------
// FileRef validity
// ---------------------------------------------------------------------------

TEST(PhaseC_FileRef, Default_IsInvalid) {
    FileRef ref;
    EXPECT_FALSE(ref.valid());
}

TEST(PhaseC_FileRef, WithDcAndId_IsValid) {
    FileRef ref;
    ref.dc_id = 2;
    ref.id = 12345;
    EXPECT_TRUE(ref.valid());
}


TEST(PhaseC_SessionBackend, Sqlite_FailedSaveRollsBack) {
    namespace fs = std::filesystem;

    const auto dir = fs::temp_directory_path() /
        ("cppgram-rollback-" + std::to_string(std::random_device{}()));

    ASSERT_TRUE(fs::create_directory(dir));

    struct Cleanup {
        fs::path path;
        ~Cleanup() {
            std::error_code ec;
            fs::remove_all(path, ec);
        }
    } cleanup{dir};

    const auto path = (dir / "session.sqlite").string();
    SqliteSessionBackend backend(path);

    SessionData first;
    first.dc_id = 2;
    first.server_ip = "127.0.0.1";
    first.server_port = 443;
    first.auth_key.assign(256, 0xAB);
    first.user_id = 123;
    first.session_string = "offline-original";

    backend.save(first);

    sqlite3* raw = nullptr;
    const int open_rc = sqlite3_open(path.c_str(), &raw);
    std::unique_ptr<sqlite3, decltype(&sqlite3_close)>
        db(raw, sqlite3_close);

    ASSERT_EQ(open_rc, SQLITE_OK);

    ASSERT_EQ(sqlite3_exec(
        db.get(),
        "CREATE TRIGGER reject_session_update "
        "BEFORE UPDATE ON session "
        "WHEN NEW.key = 'session_string' "
        "BEGIN "
        "SELECT RAISE(ABORT, 'forced test failure'); "
        "END;",
        nullptr, nullptr, nullptr), SQLITE_OK);

    SessionData second;
    second.dc_id = 4;
    second.server_ip = "127.0.0.2";
    second.server_port = 80;
    second.auth_key.assign(256, 0xCD);
    second.user_id = 456;
    second.session_string = "offline-replacement";

    EXPECT_THROW(backend.save(second), std::runtime_error);

    const auto loaded = backend.load();
    ASSERT_TRUE(loaded.has_value());

    EXPECT_EQ(loaded->dc_id, first.dc_id);
    EXPECT_EQ(loaded->server_ip, first.server_ip);
    EXPECT_EQ(loaded->server_port, first.server_port);
    EXPECT_EQ(loaded->auth_key, first.auth_key);
    EXPECT_EQ(loaded->user_id, first.user_id);
    EXPECT_EQ(loaded->session_string, first.session_string);

    ASSERT_EQ(sqlite3_exec(
        db.get(), "DROP TRIGGER reject_session_update;",
        nullptr, nullptr, nullptr), SQLITE_OK);

    EXPECT_NO_THROW(backend.save(second));

    const auto replaced = backend.load();
    ASSERT_TRUE(replaced.has_value());
    EXPECT_EQ(replaced->auth_key, second.auth_key);
    EXPECT_EQ(replaced->session_string, second.session_string);
}

TEST(PhaseC_StreamIntegrity, PrematureEofRejected) {
    cppgram::StreamDownload stream(
        [](std::int64_t) -> cppgram::DownloadChunk {
            return {{1, 2}, true};
        }, 10, 4);
    EXPECT_THROW(stream.read_all(), std::runtime_error);
}

TEST(PhaseC_StreamIntegrity, OversizedChunkRejected) {
    cppgram::StreamDownload stream(
        [](std::int64_t) -> cppgram::DownloadChunk {
            return {{1, 2, 3}, true};
        }, 0, 2);
    EXPECT_THROW(stream.read_all(), std::runtime_error);
}

TEST(PhaseC_StreamIntegrity, EmptyNonFinalChunkRejected) {
    cppgram::StreamDownload stream(
        [](std::int64_t) -> cppgram::DownloadChunk {
            return {{}, false};
        });
    EXPECT_THROW(stream.read_all(), std::runtime_error);
}

TEST(PhaseC_StreamIntegrity, ExactSizeStopsFetching) {
    int calls = 0;
    cppgram::StreamDownload stream(
        [&calls](std::int64_t) -> cppgram::DownloadChunk {
            ++calls;
            return {{1, 2, 3, 4}, false};
        }, 4, 4);

    EXPECT_EQ(stream.read_all().size(), 4u);
    EXPECT_EQ(calls, 1);
}

TEST(PhaseC_StreamIntegrity, ExpectedSizeExceededRejected) {
    cppgram::StreamDownload stream(
        [](std::int64_t) -> cppgram::DownloadChunk {
            return {{1, 2, 3}, true};
        }, 2, 4);
    EXPECT_THROW(stream.read_all(), std::runtime_error);
}

TEST(PhaseC_SessionPersistence, SaltAndTimeOffsetRoundtrip) {
    cppgram::SqliteSessionBackend backend(":memory:");

    cppgram::SessionData data;
    data.dc_id = 2;
    data.auth_key.resize(256, 42);
    data.server_salt = 0xffffffffffffffffULL;
    data.time_offset = -123456;

    backend.save(data);

    const auto loaded = backend.load();
    ASSERT_TRUE(loaded.has_value());
    EXPECT_EQ(loaded->server_salt, data.server_salt);
    EXPECT_EQ(loaded->time_offset, data.time_offset);
    EXPECT_EQ(loaded->auth_key, data.auth_key);
}

TEST(PhaseC_SessionPersistence, MemoryPreservesProtocolState) {
    cppgram::MemorySessionBackend backend;

    cppgram::SessionData data;
    data.dc_id = 4;
    data.server_salt = 123456789ULL;
    data.time_offset = -90;

    backend.save(data);

    const auto loaded = backend.load();
    ASSERT_TRUE(loaded.has_value());
    EXPECT_EQ(loaded->server_salt, data.server_salt);
    EXPECT_EQ(loaded->time_offset, data.time_offset);

    backend.clear();
    EXPECT_FALSE(backend.load().has_value());
}

namespace {
struct BackendTestEnvironment {
    std::optional<std::string> previous;

    BackendTestEnvironment() {
        if (const char* value =
                std::getenv("CPPGRAM_SESSION_PASSPHRASE")) {
            previous = value;
        }
    }

    ~BackendTestEnvironment() {
        if (previous) {
            ::setenv("CPPGRAM_SESSION_PASSPHRASE",
                     previous->c_str(), 1);
        } else {
            ::unsetenv("CPPGRAM_SESSION_PASSPHRASE");
        }
    }
};

struct BackendTestDirectory {
    std::string path;

    BackendTestDirectory() {
        path = (std::filesystem::temp_directory_path() /
                "cppgram-backend-XXXXXX").string();
        if (!::mkdtemp(path.data())) {
            throw std::runtime_error("mkdtemp failed");
        }
    }

    ~BackendTestDirectory() {
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
    }
};
}

TEST(PhaseC_SessionSecurity, EncryptedKeyRoundtrip) {
    BackendTestEnvironment env;
    ::setenv("CPPGRAM_SESSION_PASSPHRASE", "offline-test-only", 1);

    SqliteSessionBackend backend(":memory:");
    SessionData data;
    data.dc_id = 2;
    data.auth_key.resize(256, 71);
    backend.save(data);

    const auto loaded = backend.load();
    ASSERT_TRUE(loaded.has_value());
    EXPECT_EQ(loaded->auth_key, data.auth_key);
}

TEST(PhaseC_SessionSecurity, WrongPassphraseRejected) {
    BackendTestEnvironment env;
    ::setenv("CPPGRAM_SESSION_PASSPHRASE", "offline-correct", 1);

    SqliteSessionBackend backend(":memory:");
    SessionData data;
    data.dc_id = 2;
    data.auth_key.resize(256, 72);
    backend.save(data);

    ::setenv("CPPGRAM_SESSION_PASSPHRASE", "offline-wrong", 1);
    EXPECT_THROW(backend.load(), std::runtime_error);
}

TEST(PhaseC_SessionSecurity, MissingPassphraseRejected) {
    BackendTestEnvironment env;
    ::setenv("CPPGRAM_SESSION_PASSPHRASE", "offline-test-only", 1);

    SqliteSessionBackend backend(":memory:");
    SessionData data;
    data.dc_id = 2;
    data.auth_key.resize(256, 73);
    backend.save(data);

    ::unsetenv("CPPGRAM_SESSION_PASSPHRASE");
    EXPECT_THROW(backend.load(), std::runtime_error);
}

TEST(PhaseC_SessionSecurity, PrivateDatabasePermissions) {
    BackendTestDirectory dir;
    const auto path = dir.path + "/session.db";
    SqliteSessionBackend backend(path);

    struct stat info{};
    ASSERT_EQ(::stat(path.c_str(), &info), 0);
    EXPECT_EQ(info.st_mode & 0777, 0600);
}

TEST(PhaseC_SessionSecurity, DatabaseSymlinkRejected) {
    BackendTestDirectory dir;
    const auto target = dir.path + "/target.db";
    const auto link = dir.path + "/link.db";

    SqliteSessionBackend backend(target);
    ASSERT_EQ(::symlink(target.c_str(), link.c_str()), 0);

    EXPECT_THROW(SqliteSessionBackend{link}, std::runtime_error);
}

TEST(PhaseC_SessionSecurity, DatabaseHardlinkRejected) {
    BackendTestDirectory dir;
    const auto target = dir.path + "/target.db";
    const auto link = dir.path + "/hardlink.db";

    SqliteSessionBackend backend(target);
    ASSERT_EQ(::link(target.c_str(), link.c_str()), 0);

    EXPECT_THROW(SqliteSessionBackend{link}, std::runtime_error);
}

TEST(PhaseC_SessionSecurity, SessionStringEncryptedRoundtrip) {
    BackendTestEnvironment env;
    BackendTestDirectory dir;
    ::setenv("CPPGRAM_SESSION_PASSPHRASE", "offline-test-only", 1);

    const auto path = dir.path + "/session.db";
    SqliteSessionBackend backend(path);
    SessionData data;
    data.dc_id = 2;
    data.auth_key.resize(256, 81);
    data.session_string = "offline-secret-session-string";
    backend.save(data);

    auto loaded = backend.load();
    ASSERT_TRUE(loaded.has_value());
    EXPECT_EQ(loaded->session_string, data.session_string);

    sqlite3* db = nullptr;
    ASSERT_EQ(sqlite3_open_v2(path.c_str(), &db,
        SQLITE_OPEN_READONLY, nullptr), SQLITE_OK);

    sqlite3_stmt* stmt = nullptr;
    const int rc = sqlite3_prepare_v2(db,
        "SELECT value FROM session WHERE key='session_string'",
        -1, &stmt, nullptr);

    EXPECT_EQ(rc, SQLITE_OK);
    if (rc == SQLITE_OK) {
        EXPECT_EQ(sqlite3_step(stmt), SQLITE_ROW);
        const auto* bytes = static_cast<const std::uint8_t*>(
            sqlite3_column_blob(stmt, 0));
        const int size = sqlite3_column_bytes(stmt, 0);
        EXPECT_TRUE(session_crypto::is_encrypted(
            std::span<const std::uint8_t>(bytes, size)));
    }
    sqlite3_finalize(stmt);
    sqlite3_close(db);
}

TEST(PhaseC_SessionSecurity, MissingPassphraseCannotOverwrite) {
    BackendTestEnvironment env;
    ::setenv("CPPGRAM_SESSION_PASSPHRASE", "offline-test-only", 1);
    SqliteSessionBackend backend(":memory:");

    SessionData original;
    original.dc_id = 2;
    original.auth_key.resize(256, 82);
    backend.save(original);

    auto replacement = original;
    replacement.auth_key.assign(256, 83);

    ::unsetenv("CPPGRAM_SESSION_PASSPHRASE");
    EXPECT_THROW(backend.save(replacement), std::runtime_error);

    ::setenv("CPPGRAM_SESSION_PASSPHRASE", "offline-test-only", 1);
    const auto loaded = backend.load();
    ASSERT_TRUE(loaded.has_value());
    EXPECT_EQ(loaded->auth_key, original.auth_key);
}

TEST(PhaseC_SessionSecurity, WrongPassphraseCannotOverwrite) {
    BackendTestEnvironment env;
    ::setenv("CPPGRAM_SESSION_PASSPHRASE", "offline-correct", 1);
    SqliteSessionBackend backend(":memory:");

    SessionData original;
    original.dc_id = 2;
    original.auth_key.resize(256, 84);
    backend.save(original);

    auto replacement = original;
    replacement.auth_key.assign(256, 85);

    ::setenv("CPPGRAM_SESSION_PASSPHRASE", "offline-wrong", 1);
    EXPECT_THROW(backend.save(replacement), std::runtime_error);

    ::setenv("CPPGRAM_SESSION_PASSPHRASE", "offline-correct", 1);
    const auto loaded = backend.load();
    ASSERT_TRUE(loaded.has_value());
    EXPECT_EQ(loaded->auth_key, original.auth_key);
}

TEST(PhaseC_PeerCache, DistinctPeerKinds) {
    PeerCache cache(":memory:");
    cache.store(PeerRef{PeerKind::User, 77, 11, true});
    cache.store(PeerRef{PeerKind::Channel, 77, 22, true});
    EXPECT_EQ(cache.size(), 2u);
    EXPECT_FALSE(cache.lookup(77));
    ASSERT_TRUE(cache.lookup(PeerKind::User, 77));
    EXPECT_EQ(cache.lookup(PeerKind::User, 77)->peer.access_hash, 11);
    ASSERT_TRUE(cache.lookup(PeerKind::Channel, 77));
    EXPECT_EQ(cache.lookup(PeerKind::Channel, 77)->peer.access_hash, 22);
}
TEST(PhaseC_PeerCache, PartialUpdatePreservesHash) {
    PeerCache cache(":memory:");
    cache.store(PeerRef{PeerKind::User, 77, 11, true}, "alice", "Alice");
    cache.store(PeerRef{PeerKind::User, 77, 0, false});
    auto entry = cache.lookup("@ALICE");
    ASSERT_TRUE(entry);
    EXPECT_TRUE(entry->peer.has_access_hash);
    EXPECT_EQ(entry->peer.access_hash, 11);
    EXPECT_EQ(entry->display_name, "Alice");
}
