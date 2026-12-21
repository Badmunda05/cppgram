// SPDX-License-Identifier: MIT
// CppGram raw API — phone namespace types.
//
// Using-declarations for every phone_* / phone[A-Z]* type struct from
// cppgram::mtproto::tl::types into cppgram::raw::phone::types.
// Source of truth: include/cppgram/mtproto/schema/api.h (TL generator output).
#pragma once
#include <cppgram/mtproto/schema/api.h>

namespace cppgram::raw::phone::types {
    using ::cppgram::mtproto::tl::types::phoneCall;
    using ::cppgram::mtproto::tl::types::phoneCallAccepted;
    using ::cppgram::mtproto::tl::types::phoneCallDiscardReasonBusy;
    using ::cppgram::mtproto::tl::types::phoneCallDiscardReasonDisconnect;
    using ::cppgram::mtproto::tl::types::phoneCallDiscardReasonHangup;
    using ::cppgram::mtproto::tl::types::phoneCallDiscardReasonMigrateConferenceCall;
    using ::cppgram::mtproto::tl::types::phoneCallDiscardReasonMissed;
    using ::cppgram::mtproto::tl::types::phoneCallDiscarded;
    using ::cppgram::mtproto::tl::types::phoneCallEmpty;
    using ::cppgram::mtproto::tl::types::phoneCallProtocol;
    using ::cppgram::mtproto::tl::types::phoneCallRequested;
    using ::cppgram::mtproto::tl::types::phoneCallWaiting;
    using ::cppgram::mtproto::tl::types::phoneConnection;
    using ::cppgram::mtproto::tl::types::phoneConnectionWebrtc;
    using ::cppgram::mtproto::tl::types::phone_exportedGroupCallInvite;
    using ::cppgram::mtproto::tl::types::phone_groupCall;
    using ::cppgram::mtproto::tl::types::phone_groupCallStars;
    using ::cppgram::mtproto::tl::types::phone_groupCallStreamChannels;
    using ::cppgram::mtproto::tl::types::phone_groupCallStreamRtmpUrl;
    using ::cppgram::mtproto::tl::types::phone_groupParticipants;
    using ::cppgram::mtproto::tl::types::phone_joinAsPeers;
    using ::cppgram::mtproto::tl::types::phone_phoneCall;

} // namespace cppgram::raw::phone::types
