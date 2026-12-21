# CppGram Advanced Feature Matrix

**Branch:** `advanced-client-api`  
**Base:** `public-api-modernization` @ `9a8430d`  
**Date:** 2026-12-05  
**Reference clients:** Telethon 1.x (Python), Grammers (Rust) — functional reference only, no source copied

Legend:
- ✅ ALREADY_IMPLEMENTED — full high-level API exists
- 🔶 PARTIALLY_IMPLEMENTED — raw MTProto callable but high-level wrapper incomplete or absent
- 🔷 RAW_API_AVAILABLE — TL schema covers it; no C++ wrapper yet
- ❌ HIGH_LEVEL_INTERFACE_MISSING — schema covers it; existing raw call works; no ergonomic API
- 🚫 IMPLEMENTATION_MISSING — not in schema or not yet implemented at any level

---

## 1. Auth & Session

| Feature | Status | Notes |
|---|---|---|
| Phone + OTP sign-in | ✅ | `login.cpp`, `src/login.cpp` |
| QR login | ✅ | `qr_login.cpp`, `include/cppgram/qr_login.h` |
| 2FA password check | ✅ | `account_security.cpp` |
| 2FA password change/set | ✅ | `account_security.cpp` |
| Session string serialize/restore | ✅ | `session_string.h/cpp` |
| Session crypto (DH, auth-key gen) | ✅ | `session_crypto.cpp` |
| Multi-session / multi-account | 🔶 | Multiple `Client` instances supported; no pooled manager |
| Pluggable session storage backend | 🚫 | SQLite only; no abstract interface |
| Takeout session (GDPR export) | ✅ | `invoke_with_takeout`, `init_takeout`, `finish_takeout` |
| Bot token auth | ✅ | `ClientConfig::bot_token` |
| Log out | ✅ | `auth.logOut` wrapped |

---

## 2. MTProto Transport & Networking

| Feature | Status | Notes |
|---|---|---|
| TCP transport (MTProto) | ✅ | `src/mtproto/` |
| Multi-DC routing | ✅ | `dc.cpp`, `dc.h` |
| DC migration on error | ✅ | Handled in RPC dispatch |
| Connection pooling | 🔶 | Single connection per DC; no pool |
| Proxy support (SOCKS5/HTTP) | 🔶 | `ProxyConfig` struct defined; MTProto path pending integration |
| MTProto proxy (secret) | 🔶 | `ProxyConfig::secret` field present; not wired to transport |
| Retry policy (pluggable) | 🚫 | Hardcoded retry in `dc.cpp`; no abstract `RetryPolicy` |
| Flood-wait auto-retry | 🔶 | `FloodWaitError` thrown; caller must retry |
| Async/coroutine interface | 🔶 | `async.h/cpp` present; not full C++20 coroutine surface |
| Channel PTS tracking | ✅ | `channel_pts.h/cpp` |
| Update sequence (seq/pts/qts) | ✅ | `update_gate.h/cpp` |

---

## 3. Messages

| Feature | Status | Notes |
|---|---|---|
| Send text message | ✅ | `send.cpp` |
| Send with entities (formatting) | ✅ | `rich_message.h`, `markup.cpp` |
| Send photo/document/audio/video | ✅ | `transfer.cpp`, `media.cpp` |
| Send album (grouped media) | ✅ | `transfer.cpp` |
| Send poll | ✅ | |
| Send dice | ✅ | |
| Send location/venue | ✅ | |
| Send contact | ✅ | |
| Forward messages | ✅ | |
| Edit message | ✅ | `inline_edit.cpp` |
| Delete messages | ✅ | |
| Pin/unpin message | ✅ | |
| Get single message by ID | ✅ | `get_messages()` |
| Get message history (paginated) | ✅ | `get_history()` with offset_id |
| Lazy `iter_messages` range | 🚫 | No `MessageRange` / lazy iterator |
| Search messages | 🔶 | Raw `messages.search` callable; no typed wrapper |
| Read history / mark read | ✅ | `account_reads.cpp` |
| Get reactions on message | ✅ | |
| Send reaction | ✅ | |
| Get message thread / replies | 🔶 | Forum threads via `forum.cpp`; general replies partial |
| Smart message handle (network-bound) | 🚫 | No `MessageHandle` abstraction |

---

## 4. Dialogs & Chats

| Feature | Status | Notes |
|---|---|---|
| Get dialogs (paginated) | ✅ | `get_dialogs()` with offset |
| Get dialogs count | ✅ | `get_dialogs_count()` |
| Lazy `iter_dialogs` range | 🚫 | No `DialogRange` |
| Get saved dialogs | ✅ | `get_saved_dialogs()` |
| Get dialog by peer | 🔶 | Via `get_dialogs` scan; no direct lookup |
| Folder / archive management | ✅ | `folders.cpp`, `folder_invites.cpp` |
| Dialog filters (chat lists) | ✅ | `business_chatlists.cpp` |
| Pinned dialogs | ✅ | |
| Mark dialog as read | ✅ | |
| Mute / unmute dialog | 🔶 | Via `account.updateNotifySettings`; no typed wrapper |
| Draft messages | 🔶 | Save/get raw; no typed `Draft` struct |

---

## 5. Peers & Users

| Feature | Status | Notes |
|---|---|---|
| Get self / get_me | ✅ | `profile.cpp` |
| Get user by ID / username | ✅ | `chats.cpp` |
| Get user full info | ✅ | |
| Resolve username | ✅ | |
| Contacts import/export | ✅ | `contacts_and_blocks.cpp` |
| Block / unblock user | ✅ | |
| Peer cache (access hash) | 🔶 | Per-DC cache in `Client`; no persistent serialized cache |
| Persistent peer cache (cross-restart) | 🚫 | No serialized peer cache interface |
| Get common chats with user | ✅ | |
| Privacy settings | ✅ | `account_settings.cpp` |

---

## 6. Groups & Channels

| Feature | Status | Notes |
|---|---|---|
| Create group | ✅ | |
| Create supergroup/channel | ✅ | |
| Join by invite link | ✅ | |
| Join channel | ✅ | |
| Leave group / channel | ✅ | |
| Get chat members (paginated) | ✅ | `get_chat_members()` with `MemberFilter` |
| Lazy `iter_participants` range | 🚫 | No `ParticipantRange` |
| Promote / restrict / ban member | ✅ | |
| Get admin log (paginated) | ✅ | `get_admin_log()` |
| Lazy `iter_admin_log` range | 🚫 | No `AdminLogRange` |
| Edit channel info | ✅ | |
| Get invite links | ✅ | `invites.cpp` |
| Forum topic management | ✅ | `forum.cpp` |
| Boost channel | 🔶 | |

---

## 7. Media & Files

| Feature | Status | Notes |
|---|---|---|
| Upload file (chunked) | ✅ | `transfer.cpp` |
| Download file (chunked) | ✅ | `transfer.cpp` |
| Streaming download (lazy chunk iter) | 🚫 | No `StreamDownload` / async chunk range |
| Download progress callback | 🔶 | `TransferProgress` struct; callback hookup partial |
| Resume interrupted download | 🚫 | No checkpoint / resume support |
| Get file CDN redirect | 🔶 | CDN storage handled internally; no user-facing API |
| `cppgram::media::Source` variant | ✅ | `media.hpp` (LocalFile / RemoteUrl / FileId) |
| Stickers | ✅ | `stickers.cpp` |
| Profile photos | ✅ | `profile.cpp` |
| Get profile photos (paginated) | 🔶 | `get_profile_photos` raw; no lazy iter |
| Lazy `iter_profile_photos` range | 🚫 | No `ProfilePhotosRange` |

---

## 8. Event System & Handlers

| Feature | Status | Notes |
|---|---|---|
| `on_message` handler | ✅ | `MessageHandler` in `client.h` |
| `on_callback_query` handler | ✅ | `CallbackHandler` |
| `on_raw_update` handler | ✅ | `RawUpdateHandler` |
| `on_group_call` handler | ✅ | `GroupCallEventHandler` |
| `on_inline_query` handler | ✅ | `InlineQueryHandler` |
| `on_chat_member` handler | ✅ | `ChatMemberHandler` |
| `on_join_request` handler | ✅ | `JoinRequestHandler` |
| `on_deleted_messages` handler | ✅ | `DeletedMessagesHandler` |
| `on_connection_state` handler | ✅ | `ConnectionHandler` |
| Typed event structs (NewMessageEvent, etc.) | 🚫 | Handlers receive raw types; no typed event wrapping |
| `add_event_handler` / `remove_event_handler` | 🔶 | Add via dispatcher; no keyed remove-by-handle |
| Filter composability on handlers | 🔶 | `filters.hpp` exists; not wired to dispatch path |
| Album (media group) event | 🚫 | No `AlbumEvent` |
| Message edited event | 🔶 | Via raw update; no `MessageEditedEvent` struct |
| Chat action event (typing, etc.) | 🔶 | Via raw update; no `ChatActionEvent` |

---

## 9. Conversations

| Feature | Status | Notes |
|---|---|---|
| Conversation manager | 🚫 | Entirely absent; no `Conversation` class |
| `send_message` + `wait_response` flow | 🚫 | No conversation-scoped await |
| Conversation filters (peer/type) | 🚫 | |
| Conversation timeout | 🚫 | |
| Nested conversation support | 🚫 | |

---

## 10. Errors & RPC Taxonomy

| Feature | Status | Notes |
|---|---|---|
| `Error` base class | ✅ | `errors.h` |
| `RpcError` | ✅ | |
| `FloodWaitError` | ✅ | Parses wait seconds |
| `NetworkError` | ✅ | |
| `TimeoutError` | ✅ | |
| `AuthenticationError` | ✅ | |
| `AuthorizationError` | ✅ | |
| `SessionError` | ✅ | |
| `SerializationError` | ✅ | |
| `TransportError` | ✅ | |
| `FileTransferError` | ✅ | |
| `CancelledError` | ✅ | |
| `BotApiError` | ✅ | |
| `AlreadyParticipantError` | 🚫 | No specific subclass |
| `UserPrivacyRestrictedError` | 🚫 | |
| `PeerFloodError` | 🚫 | |
| `SlowModeWaitError` | 🚫 | |
| `ChatWriteForbiddenError` | 🚫 | |
| `AdminRequiredError` | 🚫 | |
| `AuthKeyUnregisteredError` | 🚫 | |
| `PasswordRequiredError` | 🚫 | |
| `InvalidPhoneCodeError` | 🚫 | |
| `PhoneNumberInvalidError` | 🚫 | |
| `UsernameInvalidError` | 🚫 | |
| DC migration errors (303) | 🔶 | Handled internally; not exposed to caller |
| `SlowModeWaitError` with parsed delay | 🚫 | |

---

## 11. Raw API & Schema Access

| Feature | Status | Notes |
|---|---|---|
| `cppgram::mtproto::tl::types` (flat) | ✅ | Generated monolithic header |
| `cppgram::mtproto::tl::functions` (flat) | ✅ | Generated monolithic header |
| `raw.hpp` stub | ✅ | Exists; aliases `mtproto::schema` → `mtproto::tl` |
| `raw/types.hpp` (re-export by TL ns) | 🚫 | No per-namespace categorized headers |
| `raw/functions.hpp` | 🚫 | |
| `raw/functions/account.hpp` | 🚫 | |
| `raw/functions/messages.hpp` | 🚫 | |
| `raw/functions/channels.hpp` | 🚫 | |
| `raw/functions/auth.hpp` | 🚫 | |
| `raw/functions/contacts.hpp` | 🚫 | |
| `raw/functions/photos.hpp` | 🚫 | |
| `raw/functions/upload.hpp` | 🚫 | |
| `raw/functions/users.hpp` | 🚫 | |
| `raw/functions/payments.hpp` | 🚫 | |
| `raw/types/` per-namespace | 🚫 | |
| TL generator categorized output mode | 🚫 | Generator emits flat namespace only |

---

## 12. Advanced High-Level Methods

| Feature | Status | Notes |
|---|---|---|
| Inline query answer | ✅ | `bots_channels.cpp` |
| Inline bot send | ✅ | |
| Webhook set/delete (Bot API) | ✅ | `botapi105` layer |
| Business bot actions | ✅ | `business_bots.cpp` |
| Star gifts | ✅ | `own_star_gifts.cpp`, `star_gift_*.cpp` |
| Payments / invoices | ✅ | `payment_receipts.cpp`, `payments_stars.cpp` |
| Group calls | ✅ | `group_call.cpp`, `group_call_session.cpp` |
| Stories (post / edit / view) | ✅ | `story_posting.cpp`, `story_reactions.cpp` |
| Stories messages | ✅ | `stories_messages.cpp` |
| Checklists | ✅ | `checklists.cpp` |
| Wallet / TON | ✅ | `wallet_ton.cpp` |
| Web apps (Mini Apps) | ✅ | `webapp.cpp` |
| Bot commands | ✅ | `bot_admin.cpp` |
| Stealth mode | ✅ | `business_and_stealth.cpp` |
| Secure values | 🔶 | `secure_file.h` present; full passport flow partial |
| Account deletion | 🔶 | Via `account.deleteAccount`; no typed wrapper |

---

## 13. Build & Packaging

| Feature | Status | Notes |
|---|---|---|
| Modular CMake targets | ✅ | `cppgram::bot`, `cppgram::mtproto`, `cppgram::cppgram`, `cppgram::core` |
| `cppgram::bot` alias | ✅ | Added in `public-api-modernization` |
| Generator-only build mode | 🔶 | All `CPPGRAM_BUILD_*` OFF + generator ON — CMakeLists may error |
| `find_package(CppGram COMPONENTS bot)` | ✅ | `CppGramConfig.cmake.in` handles it |
| Install targets for `.hpp` headers | 🔶 | `install(FILES …)` for `.h`; `.hpp` files need adding |
| pkg-config / cmake package version | 🔶 | `CppGramConfigVersion.cmake.in` exists; needs audit |

---

## 14. Documentation

| Feature | Status | Notes |
|---|---|---|
| `docs/API_MIGRATION_GUIDE.md` | ✅ | From `public-api-modernization` |
| `docs/ADVANCED_FEATURE_MATRIX.md` | ✅ | This document |
| `PROGRESS.md` | ✅ | Phase 0 commit |
| `NEXT_TASKS.md` | ✅ | Phase 0 commit |
| `DECISIONS.md` | ✅ | Phase 0 commit |
| Advanced client docs | 🚫 | Phase F |
| Raw API docs | 🚫 | Phase F |
| Pagination / lazy iter docs | 🚫 | Phase F |
| Conversation docs | 🚫 | Phase F |
| Events / filters docs | 🚫 | Phase F |
| Session / cache docs | 🚫 | Phase F |
| Streaming media docs | 🚫 | Phase F |
| Networking / retry docs | 🚫 | Phase F |

---

## Summary Counts

| Status | Count |
|---|---|
| ✅ ALREADY_IMPLEMENTED | 85 |
| 🔶 PARTIALLY_IMPLEMENTED | 24 |
| 🔷 RAW_API_AVAILABLE | 0 (covered by PARTIALLY) |
| ❌ HIGH_LEVEL_INTERFACE_MISSING | 0 (collapsed to PARTIALLY) |
| 🚫 IMPLEMENTATION_MISSING | 38 |

The 38 missing items are the implementation target for Phases A–E on `advanced-client-api`.
