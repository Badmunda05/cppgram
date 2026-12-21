# Voice chat protocol flow

This describes the state machine and ordering rules implemented in `src/group_call.cpp` and
`src/group_call_session.cpp`. The field-level description is in `docs/VOICE_CHAT_SIGNALING.md`.

## Session states

```
        join() ok                leave() ok
 Idle ------------> Joined ------------------> Idle
   ^                  |
   |  join() fails    | leave() fails (stays Joined; leave() may retry)
   +---- (engine stopped; if the server accepted the join, leave is sent to undo it)
```

## Join

1. `session.join` reads `engine.join_payload()` and `engine.audio_source()` before any request.
2. `Client::join_group_call` rejects an empty payload, and a second join while one is recorded, before any request.
3. `phone.joinGroupCall` is sent. The response `Updates` are scanned:
   - `updates`, `updatesCombined`, and `updateShort` are the accepted shapes. Other `Updates` shapes throw.
   - Exactly one `updateGroupCallConnection` with non-empty params is required. None, two, or empty params: the join was
     accepted, so `phone.leaveGroupCall(call, source)` is sent once to undo it, then the Serialization error is thrown.
4. Only after the connection is found is the join recorded. If the undo fails, the join is recorded anyway, so a
   retry is refused until leave succeeds.
5. Group-call updates in the same response are dispatched to event handlers. The order is the response order.
6. `engine.apply_connection(params)` runs. If it throws, the engine is stopped and `phone.leaveGroupCall` undoes the join.

## Leave

1. `session.leave` stops the engine first, then sends `phone.leaveGroupCall(call, source)`.
2. Group-call updates in the leave response are dispatched.
3. The recorded join is cleared when the leave succeeds.

## Update ordering and deduplication

The group-call update constructors carry no `pts` field in the TL schema, so they are not sequenced by pts. Duplicates are
removed by the per-call version rule:

| Update | Rule | Result |
|--------|------|--------|
| `updateGroupCallParticipants(v)` | drop if `v <= last participants version` for that call | stale or duplicate removed |
| `updateGroupCall(groupCall v)` | drop if `v <= last call version` for that call | stale or duplicate removed |
| `updateGroupCall(groupCallDiscarded)` | always delivered; clears both version records for that call | call end is never lost |
| `updateGroupCallConnection` | always delivered | no version exists to compare |

The version maps live inside the Client's event adapter, one per `on_group_call_event` registration. They are guarded by
a mutex. Handlers run outside the lock.

## Error paths

| Failure | Engine | Server | Caller gets |
|---------|--------|--------|-------------|
| Join RPC error | stopped | nothing joined | the RPC error |
| Join response without connection (accepted) | not started, then stopped | leave sent to undo; join recorded only if that leave fails | `errors::Error` (Serialization) with the original reason |
| Join RPC error (rejected) | not started, then stopped | nothing joined, no leave | the RPC error |
| Join transport error or timeout | not started, then stopped | nothing automatic; outcome unknown | the transport error |
| Engine rejects connection after join | stopped | leave sent to undo, failure of that leave not reported | the engine's error |
| Leave RPC error | stopped (already) | still joined | the RPC error; `leave()` can retry |
| Destructor while joined | stopped | nothing sent | nothing |

## Flood waits and cancellation

Requests go through `Client::call_rpc`, the same path as every other request. Flood-wait handling there applies unchanged.
Group-call code adds no cancellation of its own.
