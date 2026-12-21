# Group calls

CppGram implements the Telegram group-call signaling that a voice-chat client needs: find a chat's active call, read
its state, join it, leave it, and receive typed call events. It does not run media. Media belongs to a voice engine,
such as NTgCalls, behind the `GroupCallVoiceEngine` interface.

Status: implemented and covered by offline fake-DC tests (`tests/features/group_call_fake_dc_test.cpp`). Not verified
against live Telegram. No test in this repository joins a real call.

## Boundary

| Part | Owns |
|------|------|
| CppGram (`Client`) | `phone.getGroupCall`, `phone.joinGroupCall`, `phone.leaveGroupCall`, group-call updates |
| Voice engine (your code, or NTgCalls behind an adapter) | the join payload, the audio ssrc, media, codecs, transport |
| `GroupCallSession` (`cppgram/group_call.h`) | the order of the steps between the two |

CppGram sends the join payload and returns the connection parameters as opaque JSON strings. It does not parse either.

## API

```cpp
#include "cppgram/client.h"
#include "cppgram/group_call.h"

cppgram::Client client(options);
client.connect();

cppgram::PeerRef chat = client.resolve("@some_group");
std::optional<cppgram::GroupCallRef> call = client.find_group_call(chat);   // nullopt: no active call

cppgram::GroupCallInfo info = client.get_group_call(*call);                 // title, version, counts

cppgram::GroupCallSession session(client, *call, engine);                   // engine: GroupCallVoiceEngine&
session.join(client.resolve("me"), /*muted=*/true);                          // engine payload -> server -> engine
// ... media runs in the engine ...
session.leave();                                                             // engine stop -> phone.leaveGroupCall
```

| Method | Telegram request | Notes |
|--------|------------------|-------|
| `find_group_call(chat)` | `messages.getFullChat` or `channels.getFullChannel` | Returns the `inputGroupCall` (id and access hash) from the full chat. `nullopt` when there is no call, or the call reference is not an `inputGroupCall`. Users have no group call, so a user peer throws `std::invalid_argument`. |
| `get_group_call(call, limit)` | `phone.getGroupCall` | `limit` goes to Telegram unchanged. Throws `errors::Error` (`Category::Rpc`) when the call ended. |
| `join_group_call(call, request)` | `phone.joinGroupCall` | Returns `GroupCallJoinResult` (the server's connection parameters). |
| `leave_group_call(call, source)` | `phone.leaveGroupCall` | `source` is the audio ssrc from the join payload. |
| `on_group_call_event(handler)` | none (receives updates) | Typed events, see below. |
| `GroupCallSession` | uses the three requests above | Enforces the order, see below. |

## Session rules

- `join()` asks the engine for `join_payload()` and `audio_source()`, sends the join, then calls
  `apply_connection()` with the server's parameters.
- If the join RPC fails with an RPC error, Telegram rejected the join. No leave is sent. The engine is stopped, the
  session stays `Idle`, and the RPC error is rethrown.
- If Telegram accepted the join (an `Updates` response) but the response has no `updateGroupCallConnection`, two of
  them, or an empty one, `Client::join_group_call` sends `phone.leaveGroupCall(call, source)` once to undo it. It then
  throws `errors::Error` (Serialization) with the original reason. The session stops the engine and stays `Idle`. The
  session sends no second leave.
- If that undo also fails, the original error is still the one thrown. The call stays recorded as joined, so a new join
  is refused with `std::logic_error` until `leave_group_call` succeeds.
- A transport error or timeout during the join RPC means the outcome is unknown. Nothing is undone automatically.
- If the join succeeded but `apply_connection()` throws, the engine is stopped, the server join is undone with
  `phone.leaveGroupCall`, and the engine's error is rethrown. A failure of that cleanup call is not reported.
- `GroupCallJoinRequest::source` must be the audio ssrc the payload declares. The undo for an accepted join with an
  invalid response uses it. `GroupCallSession` sets it from `audio_source()`.
- `leave()` stops the engine first, then sends `phone.leaveGroupCall`. If that call fails, the session stays `Joined`,
  and `leave()` can be called again. The engine is not started again by the session.
- The destructor stops the engine. It does not send a leave, because it cannot report a failure. Call `leave()`
  before destroying a joined session when the server state matters.
- `join()` while joined throws `std::logic_error`.

## One call per client

Telegram's `updateGroupCallConnection` does not name its call. A `Client` can therefore be joined to one group call at a
time. `join_group_call` throws `std::logic_error` while a join is recorded. The record is cleared by a successful
`leave_group_call`. Use a second `Client` (second session file) for a second call.

## Events

`on_group_call_event` delivers `GroupCallEvent` values with these kinds:

| Kind | Source update | Fields set |
|------|---------------|------------|
| `CallUpdated` | `updateGroupCall` with a `groupCall` | `info`, `version`, `call` |
| `CallDiscarded` | `updateGroupCall` with a `groupCallDiscarded` | `call` |
| `ParticipantsUpdated` | `updateGroupCallParticipants` | `call`, `version`, `participants` |
| `ConnectionUpdated` | `updateGroupCallConnection` | `connection_params`, `connection_presentation`. `call` is empty, because the update names no call. |

Version rule: for `ParticipantsUpdated` and `CallUpdated`, an update whose `version` is not greater than the last version
delivered for that call is dropped. This drops duplicates and out-of-order updates. A discard clears the version state of
that call. This is a local rule. Telegram's guarantee that `version` increases on each change is assumed, not verified
against a live account.

Updates that arrive inside a `join_group_call` or `leave_group_call` response are delivered to the same handlers. Other
group-call updates are not handled: `updateGroupCallChainBlocks`, `updateGroupCallMessage`,
`updateGroupCallEncryptedMessage`, and `updateDeleteGroupCallMessages`. They reach `on_raw_update` handlers only.

Handler exceptions are caught and reported by the Client's existing handler-error path, as for every update handler.

## Errors

| Situation | Error |
|-----------|-------|
| Telegram rejects a request | `errors::RpcError` or the mapped `errors::Error` category, as for every RPC |
| Join response has no `updateGroupCallConnection` | `errors::Error` with `Category::Serialization`. The join is not recorded. |
| Empty `params_json` | `std::invalid_argument` before any request |
| Join while a join is recorded | `std::logic_error` before any request |
| Call already ended in `get_group_call` | `errors::Error` with `Category::Rpc` |

## Not implemented

See `docs/VOICE_CHAT_SIGNALING.md` for the full list. Among them: creating, inviting to, and discarding calls; editing
participants (mute, volume, raise hand); join-as lookup; invite links; presentation (screen share); streams and RTMP;
call messages and paid stars; and the `updateGroupCall*` types listed above.

## Examples

- `examples/group_call_join.cpp`: join with a payload produced by a separate engine, through a file adapter.
- `examples/group_call_leave.cpp`: leave from another process, given the call id, access hash, and ssrc.
- `examples/group_call_events.cpp`: print group-call events.
- `examples/ntgcalls_integration_outline.cpp`: adapter shape. It is not an NTgCalls binding.
