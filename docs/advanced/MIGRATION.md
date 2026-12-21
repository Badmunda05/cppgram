# Migration Guide

**Branch:** `advanced-client-api`  
**From:** `public-api-modernization` (9a8430d)  
**To:** `advanced-client-api` (Phase F)

---

## Breaking Changes

None. All existing `Client` API is preserved. The advanced-client-api branch adds new
headers and new methods; it does not remove or rename any public symbol from the
`public-api-modernization` base.

---

## New Headers to Include

| Feature | Header |
|---------|--------|
| Lazy pagination | `#include <cppgram/pagination.hpp>` |
| Conversation manager | `#include <cppgram/conversation.hpp>` |
| Typed event handlers | `#include <cppgram/events.hpp>` |
| Smart message handles | `#include <cppgram/message_handle.hpp>` |
| Peer cache | `#include <cppgram/peer_cache.hpp>` |
| Session backend | `#include <cppgram/session_backend.hpp>` |
| Streaming download | `#include <cppgram/stream.hpp>` |
| Retry policy | `#include <cppgram/retry.hpp>` |
| Raw MTProto API | `#include <cppgram/raw.hpp>` |

---

## Field Name Changes (from raw MTProto to high-level)

The high-level `Message` struct uses names that differ from the raw TL schema:

| Raw TL field | High-level field |
|-------------|-----------------|
| `peer_id` | `chat` |
| `out` | `outgoing` |
| `grouped_id` | *(not exposed at high level; handled by AlbumEvent)* |
| `media.file_id` | `media.id` |
| `media.file_size` | `media.size` |

These are the same names as in the `public-api-modernization` branch; nothing changed
here. They appear in this guide for users migrating from the raw API or Bot API adapter.

---

## Upgrading the Session File

SQLite session files from `public-api-modernization` are forward-compatible. The
`SqliteSessionBackend` uses `CREATE TABLE IF NOT EXISTS` for all tables and adds the
`peer_cache` table on first use. No migration script is needed.

---

## Retry Policy Default

The default retry policy on `advanced-client-api` is `ExponentialBackoffPolicy` with
5 attempts, 1s base, 60s cap, `honour_flood_wait = true`. Previously, retry behaviour
was implemented ad-hoc inside the transport. The observable difference: on
`FLOOD_WAIT_N`, the library now sleeps exactly N seconds before retrying rather than
immediately propagating the exception. If your code caught `FloodWait` and slept
manually, remove that code or switch to `NoRetryPolicy`.

---

## Checking for `std::nullopt` vs Exceptions

`Conversation::wait_response()` returns `std::optional<Message>` (nullopt on timeout
or cancel) rather than throwing. Update any code that expected an exception from a
timeout.

---

## Bot API 10.5 Notes

New types from Bot API 10.5 (`Star gifts`, `Subscription invite links`,
`Business connection` updates) are available through the typed event system. If you
previously ignored unknown update types with a catch-all handler, those updates will
now fire typed handlers — make sure typed handler registration doesn't duplicate work.
