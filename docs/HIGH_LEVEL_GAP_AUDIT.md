# CppGram High-Level Method Gap Audit

**Branch:** `advanced-client-api`  
**Date:** 2026-12-07  
**Against:** MTProto Layer 233 schema (`schema/main_api.tl`)  
**Scope:** `Client` public API — gaps vs. what a user familiar with Telethon or the Bot API would expect.

---

## Methodology

Enumerated every `Client::` public method (from `include/cppgram/client.h`) and compared it
against the full TL schema, the Bot API 10.5 method list, and the Telethon reference.
Each item is classified:

| Symbol | Meaning |
|--------|---------|
| ✅ | Fully implemented |
| 🔶 | Partially implemented or stub present |
| 🚫 | Missing — not yet implemented |
| 🔧 | Phase E target — planned for this phase |

---

## 1. Messages

| Method | Status | Notes |
|--------|--------|-------|
| `send_message` | ✅ | Text + entities; reply_to; effect_id |
| `send_photo` / `send_document` | ✅ | Via `send_media` |
| `send_album` (media groups) | 🔶 | `send_media_group` exists; grouped_id not plumbed into events yet |
| `edit_message` | ✅ | Text; markup |
| `delete_messages` | ✅ | Single / bulk, revoke |
| `pin_message` / `unpin_message` | ✅ | |
| `forward_messages` | ✅ | |
| `get_messages` / `get_history` | ✅ | |
| `search_messages` | ✅ | |
| `get_message_reactions` | ✅ | |
| `send_reaction` | ✅ | |
| `translate_message` | 🔶 | Struct exists; not exposed as a convenience method |
| `send_scheduled_message` | 🚫 | No scheduling API |
| `get_scheduled_messages` | 🚫 | |
| `send_poll` / `stop_poll` | ✅ | |
| `get_poll_voters` | ✅ | |
| `send_dice` | 🚫 | No dice/random emoji send |
| `send_game` | 🚫 | No game support |
| `set_game_score` | 🚫 | |

---

## 2. Dialogs / Chats

| Method | Status | Notes |
|--------|--------|-------|
| `get_dialogs` | ✅ | |
| `iter_dialogs` | ✅ | Phase B lazy range |
| `create_group` | ✅ | |
| `create_channel` | ✅ | |
| `get_full_chat` / `get_full_channel` | ✅ | |
| `edit_chat_title` / `edit_chat_description` | ✅ | |
| `edit_chat_photo` | ✅ | |
| `delete_channel` / `delete_group` | ✅ | |
| `get_chat_members` | ✅ | |
| `iter_participants` | ✅ | Phase B |
| `add_chat_member` / `kick_chat_member` | ✅ | |
| `promote_chat_member` | ✅ | |
| `restrict_chat_member` | ✅ | |
| `ban_chat_member` | ✅ | |
| `get_admin_log` / `iter_admin_log` | ✅ | Phase B |
| `set_slow_mode` | 🚫 | No slowmode setter |
| `set_chat_permissions` | 🚫 | No default permissions setter |
| `join_chat` / `leave_chat` | ✅ | |
| `get_invite_link` | ✅ | |
| `revoke_invite_link` | ✅ | |
| `get_chat_join_requests` | ✅ | |
| `approve_join_request` | ✅ | |

---

## 3. Users / Contacts

| Method | Status | Notes |
|--------|--------|-------|
| `get_me` | ✅ | |
| `get_user` / `get_users` | ✅ | |
| `resolve_peer` | ✅ | Username → PeerRef |
| `get_profile_photos` / `iter_profile_photos` | ✅ | Phase B |
| `update_profile` | ✅ | |
| `set_username` | ✅ | |
| `block_user` / `unblock_user` | ✅ | |
| `get_contacts` | ✅ | |
| `import_contacts` / `delete_contacts` | ✅ | |
| `get_common_chats` | ✅ | |
| `get_nearby_chats` | 🚫 | No location-based peer discovery |

---

## 4. Media / Files

| Method | Status | Notes |
|--------|--------|-------|
| `download_file` (buffer) | ✅ | Existing transfer.cpp |
| `stream_download` | 🔶 | Phase C skeleton; fetch_chunk stub pending Phase E InputFileLocation wiring |
| `download_to_file` | 🔶 | Calls stream_download; works once Phase E completes |
| `file_ref_from` | 🔶 | Extracts fields; file_reference conversion done |
| `upload_file` | ✅ | |
| `get_sticker_set` | ✅ | |
| `upload_sticker_file` | ✅ | |

**Phase E target:** Wire `fetch_chunk` to `InputDocumentFileLocation` / `InputPhotoFileLocation` based on `MediaKind`. (C-3 from NEXT_TASKS.md)

---

## 5. Bots / Inline

| Method | Status | Notes |
|--------|--------|-------|
| `answer_callback_query` | ✅ | |
| `answer_inline_query` | ✅ | |
| `answer_web_app_query` | ✅ | |
| `set_webhook` / `delete_webhook` | ✅ | (botapi105 layer) |
| `get_webhook_info` | ✅ | |
| `get_updates` | ✅ | |
| `send_invoice` | ✅ | |
| `answer_shipping_query` | ✅ | |
| `answer_pre_checkout_query` | ✅ | |
| `get_star_transactions` | ✅ | |
| `refund_star_payment` | ✅ | |
| `send_gift` | ✅ | Bot API 10.5 |
| `get_available_gifts` | ✅ | Bot API 10.5 |
| `convert_gift_to_stars` | ✅ | Bot API 10.5 |
| `create_chat_subscription_invite_link` | ✅ | Bot API 10.5 |
| `edit_chat_subscription_invite_link` | ✅ | Bot API 10.5 |
| `get_my_commands` / `set_my_commands` | ✅ | |
| `set_my_description` / `set_my_short_description` | ✅ | |
| `set_my_name` | ✅ | |
| `get_business_connection` | ✅ | Bot API 10.5 |
| `forward_message` (single) | 🚫 | Only `forward_messages` (plural) exists |
| `copy_message` / `copy_messages` | ✅ | |

---

## 6. Stories / Payments / Stars

| Method | Status | Notes |
|--------|--------|-------|
| `post_story` | ✅ | |
| `edit_story` | ✅ | |
| `delete_story` | ✅ | |
| `get_peer_stories` | ✅ | |
| `get_all_stories` | ✅ | |
| `send_payment` | ✅ | |
| `get_payment_info` | ✅ | |
| `star_gift_send` / `star_gift_convert` | ✅ | |
| `get_star_gift_options` | ✅ | |

---

## 7. Advanced (Phase B–D additions)

| Feature | Status | Notes |
|---------|--------|-------|
| `iter_messages` | ✅ | Phase B |
| `iter_dialogs` | ✅ | Phase B |
| `iter_participants` | ✅ | Phase B |
| `iter_admin_log` | ✅ | Phase B |
| `iter_profile_photos` | ✅ | Phase B |
| `conversation()` | ✅ | Phase B |
| Typed event handlers (on_new_message etc.) | ✅ | Phase B |
| `NetworkMessageHandle` | ✅ | Phase B |
| `PeerCache` | ✅ | Phase C |
| `ISessionBackend` | ✅ | Phase C |
| `StreamDownload` | 🔶 | Phase C skeleton; Phase E completes InputFileLocation |
| `RetryPolicy` / `ExponentialBackoffPolicy` | ✅ | Phase D |
| Album grouping (`AlbumEvent`) | 🔶 | Type defined; 500 ms timer needs Phase D async wiring |
| `forward_message` (single) | 🔧 | Add thin wrapper in Phase E |
| `set_slow_mode` | 🔧 | Add via channels.toggleSlowMode |
| `set_chat_permissions` | 🔧 | Add via channels.editBannedRights with default_banned_rights |
| `send_dice` | 🔧 | Add via messages.sendMedia + inputMediaDice |
| Scheduled messages | 🚫 | Out of scope for Phase E |

---

## Summary

| Category | Implemented | Partial | Missing |
|----------|-------------|---------|---------|
| Messages | 13 | 2 | 4 |
| Dialogs / Chats | 18 | 0 | 2 |
| Users / Contacts | 10 | 0 | 1 |
| Media / Files | 4 | 3 | 0 |
| Bots / Inline | 20 | 0 | 1 |
| Stories / Payments | 9 | 0 | 0 |
| Advanced (B–D) | 14 | 2 | 0 |
| **Total** | **88** | **7** | **8** |

Phase E commits will address the 🔧 items (forward_message, set_slow_mode, set_chat_permissions, send_dice).
Scheduled messages and game support are deferred (marked 🚫 — out of scope).
