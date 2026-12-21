# Voice chat signaling

This document lists the Telegram objects behind group calls, as they appear in CppGram's generated layer-233 schema
(`schema/main_api.tl`). Constructor IDs come from `include/cppgram/mtproto/schema/api.h`.

## Objects used

| Object | ID | Role |
|--------|----|------|
| `inputGroupCall#d8aa840f id:long access_hash:long` | `0xd8aa840f` | Call reference in every request |
| `groupCall#efb2b617` | `0xefb2b617` | Live call state: `version`, `participants_count`, flags |
| `groupCallDiscarded#7780bcb4` | `0x7780bcb4` | Call ended, with duration |
| `groupCallParticipant#2a3dc7ac` | `0x2a3dc7ac` | One participant: peer, `source` (ssrc), flags |
| `dataJSON#7d748d04 data:string` | `0x7d748d04` | Join payload (client to server) and connection parameters (server to client) |
| `phone.groupCall` | `0x9e727aad` | Result of `phone.getGroupCall` |
| `updateGroupCall#9d2216e0` | `0x9d2216e0` | Call state or ended |
| `updateGroupCallParticipants#f2ebdb4e` | `0xf2ebdb4e` | Participants changed, with `version` |
| `updateGroupCallConnection#0b783982` | `0x0b783982` | Connection parameters for the joined call |

## Requests

| Request | ID | Implemented |
|---------|----|-------------|
| `phone.getGroupCall#041845db call limit` | `0x041845db` | yes: `get_group_call` |
| `phone.joinGroupCall#8fb53057 muted video_stopped call join_as invite_hash public_key block params` | `0x8fb53057` | yes: `join_group_call` |
| `phone.leaveGroupCall#500377f9 call source` | `0x500377f9` | yes: `leave_group_call` |
| `phone.getGroupParticipants` | (generated) | yes, previously: `get_group_call_participants` |
| `messages.getFullChat`, `channels.getFullChannel` | (generated) | yes: used by `find_group_call` to read `call` |
| `phone.createGroupCall`, `phone.inviteToGroupCall`, `phone.discardGroupCall`, `phone.editGroupCallParticipant`, `phone.getGroupCallJoinAs`, `phone.exportGroupCallInvite`, `phone.joinGroupCallPresentation`, `phone.leaveGroupCallPresentation`, `phone.checkGroupCall`, `phone.toggleGroupCallStartSubscription`, `phone.getGroupCallChainBlocks`, `phone.getGroupCallStreamChannels`, `phone.getGroupCallStreamRtmpUrl`, `phone.getGroupCallStars` | (generated) | no wrapper. The request types exist in `api.h`, but `Client` has no method for them. |

## Join flow

```
client                 CppGram (Client)                         Telegram
  |  find_group_call(chat)  -- messages.getFullChat / channels.getFullChannel -->  |
  |  <-- inputGroupCall (id, access_hash)                                          |
  |  engine.join_payload()  (engine-defined JSON; it declares the audio ssrc)
  |  join_group_call(call, {join_as, muted, video_stopped, params})
  |                           -- phone.joinGroupCall(params=DataJSON) -->          |
  |                           <-- Updates: updateGroupCallConnection(params) ------|
  |  engine.apply_connection(params)                                              |
  |  ... media ...                                                                 |
  |  engine.stop(); leave_group_call(call, ssrc)  -- phone.leaveGroupCall -->      |
```

The join payload is produced by the voice engine. The connection parameters are produced by Telegram. CppGram passes
both through without reading their contents. The `ssrc` is supplied separately by the engine
(`GroupCallVoiceEngine::audio_source`), so CppGram does not depend on the payload's JSON layout.

## Live validation and implementation assumptions

- Live group call discovery, joining, participant updates and leaving were verified against Telegram.
- The join payload is supplied by an external voice engine and passed through as `DataJSON`.
- Audio playback was verified using an external media engine. CppGram itself does not implement audio encoding or WebRTC.
- `video_stopped` defaults to `true` in `GroupCallJoinRequest`. This is the audio-only choice. Telegram's default is
  not used.
- `version` on `groupCall` and `updateGroupCallParticipants` increases with each change.
- `updateGroupCallConnection` belongs to the call the account joined. The schema does not name the call.
