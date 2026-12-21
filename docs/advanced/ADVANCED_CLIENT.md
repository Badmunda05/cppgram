# CppGram Advanced Client API

**Branch:** `advanced-client-api`  
**Layer:** MTProto Layer 233 · Bot API 10.5

---

## Overview

The advanced-client-api branch adds a high-level developer-friendly layer on top of the existing
`Client` class. It provides lazy paginated ranges, a conversation manager, typed event structs,
smart message handles, a persistent peer cache, a pluggable session backend, streaming media
download, and a retry policy interface — all without touching the MTProto transport layer.

---

## Lazy Paginated Ranges

```cpp
#include <cppgram/pagination.hpp>

// Iterate messages from newest to oldest
for (const cppgram::Message& msg : client.iter_messages(peer, /*limit=*/200)) {
    std::cout << msg.text << "\n";
}

// Iterate dialogs
for (const cppgram::Dialog& dlg : client.iter_dialogs()) {
    std::cout << dlg.title << "\n";
}

// Iterate channel participants
for (const cppgram::ChatMember& m : client.iter_participants(channel)) {
    std::cout << m.user_id << "\n";
}
```

`LazyRange<T>` is a C++20 input-iterator-based range.  Pages are fetched on demand.
Iteration stops when the fetcher reports `has_more = false` or the optional `limit` is
reached. Copies of the range are not supported (hold by reference or move).

---

## Conversation Manager

```cpp
#include <cppgram/conversation.hpp>

// RAII scoped — automatically deregisters on destruction.
auto conv = client.conversation(peer);
conv.send_message("What is your name?");

// Block up to 30 s for a reply.
auto reply = conv.wait_response(std::chrono::seconds(30));
if (reply) {
    client.send_message(peer, "Hello, " + reply->text + "!");
}

// With an optional filter:
auto filtered = conv.wait_response(
    cppgram::filters::text(),
    std::chrono::seconds(60));
```

**Thread safety:** `Conversation` is move-only. `wait_response()` blocks the calling thread
using `std::condition_variable`. Multiple conversations on different peers are independent.

---

## Typed Event Handlers

```cpp
#include <cppgram/events.hpp>

client.on_new_message([](const cppgram::NewMessageEvent& e) {
    if (e.message.text == "ping") {
        e.client.send_message(e.peer(), "pong");
    }
});

client.on_message_edited([](const cppgram::MessageEditedEvent& e) {
    std::cout << "Edited: " << e.message.text << "\n";
});

client.on_album([](const cppgram::AlbumEvent& e) {
    std::cout << "Album with " << e.messages.size() << " photos\n";
});
```

Typed handlers coexist with the existing `on_message(Filter, Handler)` API.

---

## Smart Message Handles

```cpp
#include <cppgram/message_handle.hpp>

// NetworkMessageHandle — deferred RPC
auto h = client.send_message_handle(peer, "Hello");
h.edit("Hello, world!");
h.reply("PS: bye!");
h.delete_message(/*revoke=*/true);
h.pin();
h.forward_to(other_peer);

// PureMessageHandle — read-only copy
cppgram::PureMessageHandle p{incoming_msg};
std::cout << p.id() << " " << p.peer().id << "\n";

// Discriminated union
cppgram::MessageHandle mh = h;
std::cout << cppgram::message_id(mh) << "\n";
```

---

## Peer Cache

```cpp
#include <cppgram/peer_cache.hpp>

// Shared SQLite-backed cache (same file as session).
cppgram::PeerCache* cache = client.peer_cache(); // nullptr for memory sessions

if (cache) {
    auto entry = cache->lookup("alice");  // by username
    auto entry2 = cache->lookup(123456); // by peer ID

    cache->store(peer, "alice", "Alice Smith");
    cache->evict_stale(std::chrono::hours(24));
}
```

---

## Session Backend

```cpp
#include <cppgram/session_backend.hpp>

// Use the default SQLite backend (same as before).
auto backend = cppgram::make_session_backend("my.session");

// In-memory for tests.
auto mem = cppgram::make_session_backend("");

// Custom backend.
class RedisBackend : public cppgram::ISessionBackend {
    std::optional<cppgram::SessionData> load() override { ... }
    void save(const cppgram::SessionData&) override { ... }
    void clear() override { ... }
    bool is_persistent() const noexcept override { return true; }
    std::string description() const override { return "redis://..."; }
};
```

---

## Streaming Media Download

```cpp
#include <cppgram/stream.hpp>

auto ref = client.file_ref_from(message);  // extract FileRef from media
if (ref.valid()) {
    // Download to file
    client.download_to_file(ref, "/tmp/photo.jpg");

    // Or stream chunk by chunk
    for (const auto& chunk : client.stream_download(ref)) {
        out.write(chunk.data(), chunk.size());
    }
}
```

---

## Retry Policy

```cpp
#include <cppgram/retry.hpp>

// Default: ExponentialBackoffPolicy (5 attempts, honours FLOOD_WAIT).
// Override:
client.set_retry_policy(std::make_unique<cppgram::ExponentialBackoffPolicy>(
    /*max_attempts=*/10,
    /*base_delay=*/std::chrono::seconds(1),
    /*max_delay=*/std::chrono::minutes(2),
    /*honour_flood_wait=*/true
));

// Disable retries for one-shot clients:
client.set_retry_policy(std::make_unique<cppgram::NoRetryPolicy>());
```

---

## Raw API Access

```cpp
#include <cppgram/raw.hpp>
#include <cppgram/raw/functions/messages.hpp>

// Call any TL function directly
auto result = client.call_rpc(cppgram::raw::messages::sendMessage{...});
```

See `docs/advanced/RAW_API.md` for the full raw API reference.
