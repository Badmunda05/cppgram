# Voice chat implementation matrix

Status key: **Implemented** (code and offline test), **Partial** (code without a test, or a subset), **Missing**
(not implemented), **N/A** (out of scope for signaling).

| Component | Status | Where | Test |
|-----------|--------|-------|------|
| Schema for all group-call types and functions (layer 233) | Implemented (generated, shared with Kurigram) | `schema/main_api.tl`, `api.h` | `schema_layer_test` (existing) |
| `get_group_call_participants` (phone.getGroupParticipants) | Implemented (existing) | `src/messages_more.cpp` | existing fake-DC tests |
| `find_group_call` (active call of a chat) | Implemented | `src/group_call.cpp` | `FindGroupCallReturnsTheChannelsActiveCallOrNothing` |
| `get_group_call` (phone.getGroupCall) | Implemented | `src/group_call.cpp` | `GetGroupCallReturnsTheCallInfo` |
| `join_group_call` (phone.joinGroupCall, connection parsing) | Implemented | `src/group_call.cpp` | `JoinSendsThePayloadAndReturnsTheServerConnection`, `JoinWithoutAConnectionIsASerializationErrorAndDoesNotRecordTheJoin` |
| One-call-per-client rule | Implemented | `src/group_call.cpp` | `SecondJoinWhileJoinedIsRejectedLocallyUntilLeave` |
| `leave_group_call` (phone.leaveGroupCall with source) | Implemented | `src/group_call.cpp` | `LeaveSendsTheDeclaredSource` |
| `updateGroupCallParticipants` events, dedupe by version | Implemented | `src/group_call.cpp` | `ParticipantUpdatesAreDeliveredOncePerNewerVersion` |
| `updateGroupCall` events (CallUpdated, CallDiscarded), dedupe | Implemented | `src/group_call.cpp` | `CallUpdatesAndDiscardArriveAsTypedEvents` |
| `updateGroupCallConnection` event | Implemented | `src/group_call.cpp` | `ParticipantUpdatesAreDeliveredOncePerNewerVersion` (connection event in the same response) |
| Voice-engine boundary (`GroupCallVoiceEngine`) | Implemented | `include/cppgram/group_call.h` | mock engine in session tests |
| `GroupCallSession` join/leave/failure order | Implemented | `src/group_call_session.cpp` | `JoinThenLeaveFollowsTheEngineContract`, `FailedJoinStopsTheEngineAndStaysIdle`, `EngineRejectionAfterAJoinUndoesTheServerSideJoin`, `FailedLeaveKeepsTheSessionJoinedSoItCanRetry`, `DestroyingAJoinedSessionStopsTheEngineWithoutSendingLeave` |
| Flood-wait and retry | Inherited from `call_rpc` (existing), not re-tested for group calls | `src/client.cpp` | existing retry tests |
| Cancellation | Partial: the Client's existing cancel behavior applies to the RPCs. No group-call-specific cancel. | | |
| Concurrent independent call sessions | N/A by protocol: one join per client (see `docs/GROUP_CALLS.md`) | | |
| `phone.createGroupCall` | Missing (TL generated, no wrapper) | | |
| `phone.inviteToGroupCall` | Missing | | |
| `phone.discardGroupCall` | Missing | | |
| `phone.editGroupCallParticipant` (mute, volume, raise hand) | Missing | | |
| `phone.getGroupCallJoinAs` | Missing: join-as must be passed in (`resolve("me")` or a managed channel) | | |
| `phone.exportGroupCallInvite`, invite links | Missing | | |
| `phone.joinGroupCallPresentation`, `phone.leaveGroupCallPresentation` | Missing | | |
| `phone.checkGroupCall`, `phone.toggleGroupCallStartSubscription` | Missing | | |
| `phone.getGroupCallChainBlocks` and `updateGroupCallChainBlocks` | Missing | | |
| `phone.getGroupCallStreamChannels`, `phone.getGroupCallStreamRtmpUrl`, stream data | Missing | | |
| `phone.getGroupCallStars`, paid messages, `updateGroupCallMessage` | Missing | | |
| `updateGroupCallEncryptedMessage`, `updateDeleteGroupCallMessages` | Missing | | |
| Media, codecs, RTP, WebRTC | N/A by design (voice engine) | | |
| Live Telegram verification of join | Missing: not run in this environment | | |
