# CppGram Advanced Implementation Provenance

**Branch:** `advanced-client-api`  
**Date:** 2026-12-05  
**Reference clients:** Telethon 1.x (Python, GPL-3.0), Grammers (Rust, MIT)

This document records every design decision that was informed by studying the
Telethon or Grammers codebases as functional references. It documents:
- What the reference client does
- The independent CppGram design
- Material differences

**No source code was copied or translated from either reference.** All
CppGram code is independently written in C++20. The reference study was
functional only: understanding the behaviour required (what the API achieves)
not the implementation (how Python/Rust code achieves it).

---

## 1. Lazy paginated ranges (`LazyRange<T>`)

### Telethon reference (functional)
Telethon provides `iter_messages(entity, limit=None, …)` and similar coroutine
generators. Callers write `async for msg in client.iter_messages(chat):`. The
generator yields messages from a cached page, then fetches the next page when
the cache is exhausted using `messages.getHistory`. Each page fetch is awaited.

### Grammers reference (functional)
Grammers exposes an `Iter` trait with `next()` returning `Future<Option<T>>`.
The `MessageIter` struct holds the current batch, offset, and total. It calls
`messages.getHistory` to refill.

### CppGram design (independent)
`LazyRange<T>` is a C++20 input-iterator-based range, not a coroutine. It holds:
- A `std::vector<T>` page buffer
- An opaque `PageCursor` (offset_id or string offset)
- A `std::function<Page<T>(PageCursor)>` fetcher

`operator++` advances the item pointer; when the page is exhausted, the fetcher
is called to load the next page. The range works with `std::ranges` algorithms
and range-for. No async machinery is required.

**Differences from Telethon:** Synchronous (no `co_await`), C++ input iterator
semantics, compile-time typed `T`, no Python generator frame state.  
**Differences from Grammers:** No Rust `Future`, no pinned heap allocation, no
async runtime dependency.

---

## 2. Conversation manager (`Conversation`)

### Telethon reference (functional)
`async with client.conversation(entity, timeout=…) as conv:` enters a context
manager that registers a temporary event handler for the peer. `await
conv.send_message(text)` sends. `await conv.get_response()` waits for the next
matching incoming message.

### Grammers reference (functional)
No dedicated `Conversation` type. Grammers users compose their own flow with
`client.iter_updates()` and async channels.

### CppGram design (independent)
`Conversation` is a RAII scoped object returned by `client.conversation(peer)`.
Internally it registers a subscription with `update_gate` for the given peer.
`send_message(text)` calls the client's send path. `wait_response(filter,
timeout)` blocks on a `std::condition_variable` waited by the subscription
callback. The subscription is deregistered on `Conversation` destruction.

**Differences from Telethon:** Synchronous blocking `wait_response` instead of
`co_await`; RAII scope instead of Python `async with`; no event loop dependency.

---

## 3. Typed RPC error hierarchy

### Telethon reference (functional)
Telethon has `errors/rpcerrorlist.py` auto-generated from a Telegram error
definition list. Each error is a Python class with a numeric code and a string
pattern. `FloodWaitError` has a `seconds` attribute parsed from the message.
Callers write `except FloodWaitError as e: await asyncio.sleep(e.seconds)`.

### Grammers reference (functional)
Grammers defines `RpcError` as a Rust struct with `code: i32` and `name: String`.
No per-error subclasses; callers match on `name`.

### CppGram design (independent)
CppGram uses concrete C++ exception subclasses following Telethon's functional
pattern (typed `catch` blocks) but independently designed:
- `RpcError` base → all Telegram RPC errors
- `FloodWaitError` → FLOOD_WAIT_X, stores `seconds_` as `std::int32_t`
- `SlowModeWaitError` → SLOW_MODE_WAIT_X, stores `seconds_`
- `AlreadyParticipantError`, `PeerFloodError`, etc. — one class per distinct pattern
- `DcMigrationError` → 303 family, stores `dc_id`
- `AuthKeyUnregisteredError`, `PasswordRequiredError`, `InvalidPhoneCodeError` → auth
  branch under `AuthenticationError`
- Factory: `classify_rpc_error(code, message)` → returns `unique_ptr<RpcError>`

The classification logic was written from the Telegram Bot API / MTProto
documentation (public), not from Telethon's auto-generated list.

**Differences from Telethon:** C++ class hierarchy vs. Python class hierarchy;
factory function instead of auto-generated from error DB; synchronous throw.  
**Differences from Grammers:** Typed subclasses vs. single struct with name string.

---

## 4. Raw API categorized headers (`raw/functions/*.hpp`)

### Telethon reference (functional)
Telethon generates one Python module per TL namespace: `telethon.functions.messages`,
`telethon.functions.channels`, etc. Each module is importable independently.
Callers write `from telethon.functions.messages import SendMessageRequest`.

### Grammers reference (functional)
`grammers-tl-types` generates one Rust module per TL namespace: `tl::functions::messages::SendMessage`.
The module hierarchy mirrors the TL dot-namespace.

### CppGram design (independent)
CppGram's TL generator emits a single flat header (`mtproto/schema/api.h`) with all
types in `cppgram::mtproto::tl::types` and `cppgram::mtproto::tl::functions`, using
underscore-prefixed names (`messages_sendMessage`). To provide per-namespace access
without changing the generator output format, Phase A adds:
- `include/cppgram/raw/functions/<ns>.hpp` — `using`-declarations for each `<ns>_*`
  function struct into namespace `cppgram::raw::<ns>`
- `include/cppgram/raw/types/<ns>.hpp` — same for `<ns>_*` / `<ns>[A-Z]*` type structs
- `include/cppgram/raw/functions.hpp` / `types.hpp` — aggregate headers

The generator extension (flag `--raw-headers`) is planned for Phase A-1 to auto-produce
identical content. Until then the hand-written `using` declarations are the deliverable.

**Differences from Telethon/Grammers:** `using`-alias wrappers over flat namespace
instead of truly separate namespaces; underscore naming convention preserved; no
codegen dependency change needed in this phase.

---

## 5. Pluggable session backend

### Telethon reference (functional)
Telethon has a `Session` abstract class with `SQLiteSession` and `MemorySession`
implementations. The session stores auth keys, DC info, and entity cache.

### Grammers reference (functional)
`grammers-session` crate defines a `Session` struct (plain Rust) with file-based
storage. No trait abstraction in the core; custom backends require forking.

### CppGram design (independent)
`ISessionBackend` is a pure abstract C++ class with virtual `load()`/`save()`/`clear()`.
`SqliteSessionBackend : public ISessionBackend` is the default. Test code can inject
`MemorySessionBackend`. The `Client` holds a `std::unique_ptr<ISessionBackend>`.

**Differences from Telethon:** C++ virtual dispatch instead of Python duck typing;
no `MemorySession` in Phase A (Phase C delivers it); same conceptual split.

---

## 6. Streaming media download

### Telethon reference (functional)
`client.download_media(message, file)` and `download_iter = client.iter_download(msg)`
yield chunks. The download can be cancelled and resumed by passing offset/limit.

### Grammers reference (functional)
`grammers-client` has `DownloadIter` returning futures for chunks. CDN redirect
is handled inside the iterator.

### CppGram design (independent)
`StreamDownload` is an input-iterator range yielding `std::span<const uint8_t>` chunks.
It wraps the existing `transfer.cpp` chunk-download logic with a cursor tracking
`offset` and `remaining`. A `progress_callback` optional can be attached. No CDN
redirect is exposed to the caller (handled internally, same as existing code).

---

## 7. `AlbumEvent` grouping

### Telethon reference (functional)
Telethon's `AlbumEvent` groups messages with the same `grouped_id` using an async
sleep-and-gather pattern: when the first message arrives with a `grouped_id`, a
short sleep is awaited to collect the rest before dispatching.

### Grammers reference (functional)
No dedicated album event in Grammers; callers check `grouped_id` manually.

### CppGram design (independent)
When `update_gate` receives a message with `grouped_id != 0`, it stores it in a
`std::map<int64_t, vector<Message>>`. A timer (default 500 ms) is started. When
the timer fires, the group is dispatched as `AlbumEvent`. If more messages with
the same `grouped_id` arrive before the timer fires, they are added to the vector.
The timer is a `std::thread` sleep per group (or reuses the existing async thread
pool in `async.cpp`).

**Differences from Telethon:** No asyncio event loop; uses a detached timer thread.
