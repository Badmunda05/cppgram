// SPDX-License-Identifier: MIT
// CppGram raw API — phone namespace functions.
//
// Auto-generated section: using-declarations for every phone_* function struct
// from cppgram::mtproto::tl::functions into cppgram::raw::phone.
// Source of truth: include/cppgram/mtproto/schema/api.h (TL generator output).
// Do not copy or translate code from this header; it is a thin alias layer.
//
// Usage:
//   #include <cppgram/raw/functions/phone.hpp>
//   cppgram::raw::phone::phone_someMethod req{};
//   auto result = client.invoke(req);
//
// Or with using namespace:
//   using namespace cppgram::raw::phone;
#pragma once
#include <cppgram/mtproto/schema/api.h>

namespace cppgram::raw::phone {
    using ::cppgram::mtproto::tl::functions::phone_acceptCall;
    using ::cppgram::mtproto::tl::functions::phone_checkGroupCall;
    using ::cppgram::mtproto::tl::functions::phone_confirmCall;
    using ::cppgram::mtproto::tl::functions::phone_createConferenceCall;
    using ::cppgram::mtproto::tl::functions::phone_createGroupCall;
    using ::cppgram::mtproto::tl::functions::phone_declineConferenceCallInvite;
    using ::cppgram::mtproto::tl::functions::phone_deleteConferenceCallParticipants;
    using ::cppgram::mtproto::tl::functions::phone_deleteGroupCallMessages;
    using ::cppgram::mtproto::tl::functions::phone_deleteGroupCallParticipantMessages;
    using ::cppgram::mtproto::tl::functions::phone_discardCall;
    using ::cppgram::mtproto::tl::functions::phone_discardGroupCall;
    using ::cppgram::mtproto::tl::functions::phone_editGroupCallParticipant;
    using ::cppgram::mtproto::tl::functions::phone_editGroupCallTitle;
    using ::cppgram::mtproto::tl::functions::phone_exportGroupCallInvite;
    using ::cppgram::mtproto::tl::functions::phone_getCallConfig;
    using ::cppgram::mtproto::tl::functions::phone_getGroupCall;
    using ::cppgram::mtproto::tl::functions::phone_getGroupCallChainBlocks;
    using ::cppgram::mtproto::tl::functions::phone_getGroupCallJoinAs;
    using ::cppgram::mtproto::tl::functions::phone_getGroupCallStars;
    using ::cppgram::mtproto::tl::functions::phone_getGroupCallStreamChannels;
    using ::cppgram::mtproto::tl::functions::phone_getGroupCallStreamRtmpUrl;
    using ::cppgram::mtproto::tl::functions::phone_getGroupParticipants;
    using ::cppgram::mtproto::tl::functions::phone_inviteConferenceCallParticipant;
    using ::cppgram::mtproto::tl::functions::phone_inviteToGroupCall;
    using ::cppgram::mtproto::tl::functions::phone_joinGroupCall;
    using ::cppgram::mtproto::tl::functions::phone_joinGroupCallPresentation;
    using ::cppgram::mtproto::tl::functions::phone_leaveGroupCall;
    using ::cppgram::mtproto::tl::functions::phone_leaveGroupCallPresentation;
    using ::cppgram::mtproto::tl::functions::phone_receivedCall;
    using ::cppgram::mtproto::tl::functions::phone_requestCall;
    using ::cppgram::mtproto::tl::functions::phone_saveCallDebug;
    using ::cppgram::mtproto::tl::functions::phone_saveCallLog;
    using ::cppgram::mtproto::tl::functions::phone_saveDefaultGroupCallJoinAs;
    using ::cppgram::mtproto::tl::functions::phone_saveDefaultSendAs;
    using ::cppgram::mtproto::tl::functions::phone_sendConferenceCallBroadcast;
    using ::cppgram::mtproto::tl::functions::phone_sendGroupCallEncryptedMessage;
    using ::cppgram::mtproto::tl::functions::phone_sendGroupCallMessage;
    using ::cppgram::mtproto::tl::functions::phone_sendSignalingData;
    using ::cppgram::mtproto::tl::functions::phone_setCallRating;
    using ::cppgram::mtproto::tl::functions::phone_startScheduledGroupCall;
    using ::cppgram::mtproto::tl::functions::phone_toggleGroupCallRecord;
    using ::cppgram::mtproto::tl::functions::phone_toggleGroupCallSettings;
    using ::cppgram::mtproto::tl::functions::phone_toggleGroupCallStartSubscription;

} // namespace cppgram::raw::phone
