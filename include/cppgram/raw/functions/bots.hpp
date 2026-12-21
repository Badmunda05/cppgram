// SPDX-License-Identifier: MIT
// CppGram raw API — bots namespace functions.
//
// Auto-generated section: using-declarations for every bots_* function struct
// from cppgram::mtproto::tl::functions into cppgram::raw::bots.
// Source of truth: include/cppgram/mtproto/schema/api.h (TL generator output).
// Do not copy or translate code from this header; it is a thin alias layer.
//
// Usage:
//   #include <cppgram/raw/functions/bots.hpp>
//   cppgram::raw::bots::bots_someMethod req{};
//   auto result = client.invoke(req);
//
// Or with using namespace:
//   using namespace cppgram::raw::bots;
#pragma once
#include <cppgram/mtproto/schema/api.h>

namespace cppgram::raw::bots {
    using ::cppgram::mtproto::tl::functions::bots_addPreviewMedia;
    using ::cppgram::mtproto::tl::functions::bots_addUsername;
    using ::cppgram::mtproto::tl::functions::bots_allowSendMessage;
    using ::cppgram::mtproto::tl::functions::bots_answerWebhookJSONQuery;
    using ::cppgram::mtproto::tl::functions::bots_canSendMessage;
    using ::cppgram::mtproto::tl::functions::bots_checkDownloadFileParams;
    using ::cppgram::mtproto::tl::functions::bots_checkUsername;
    using ::cppgram::mtproto::tl::functions::bots_createBot;
    using ::cppgram::mtproto::tl::functions::bots_deletePreviewMedia;
    using ::cppgram::mtproto::tl::functions::bots_editAccessSettings;
    using ::cppgram::mtproto::tl::functions::bots_editPreviewMedia;
    using ::cppgram::mtproto::tl::functions::bots_exportBotToken;
    using ::cppgram::mtproto::tl::functions::bots_getAccessSettings;
    using ::cppgram::mtproto::tl::functions::bots_getAdminedBots;
    using ::cppgram::mtproto::tl::functions::bots_getBotCommands;
    using ::cppgram::mtproto::tl::functions::bots_getBotInfo;
    using ::cppgram::mtproto::tl::functions::bots_getBotMenuButton;
    using ::cppgram::mtproto::tl::functions::bots_getBotRecommendations;
    using ::cppgram::mtproto::tl::functions::bots_getPopularAppBots;
    using ::cppgram::mtproto::tl::functions::bots_getPreviewInfo;
    using ::cppgram::mtproto::tl::functions::bots_getPreviewMedias;
    using ::cppgram::mtproto::tl::functions::bots_getRequestedWebViewButton;
    using ::cppgram::mtproto::tl::functions::bots_invokeWebViewCustomMethod;
    using ::cppgram::mtproto::tl::functions::bots_removeUsername;
    using ::cppgram::mtproto::tl::functions::bots_reorderPreviewMedias;
    using ::cppgram::mtproto::tl::functions::bots_reorderUsernames;
    using ::cppgram::mtproto::tl::functions::bots_requestWebViewButton;
    using ::cppgram::mtproto::tl::functions::bots_resetBotCommands;
    using ::cppgram::mtproto::tl::functions::bots_sendCustomRequest;
    using ::cppgram::mtproto::tl::functions::bots_setBotBroadcastDefaultAdminRights;
    using ::cppgram::mtproto::tl::functions::bots_setBotCommands;
    using ::cppgram::mtproto::tl::functions::bots_setBotGroupDefaultAdminRights;
    using ::cppgram::mtproto::tl::functions::bots_setBotInfo;
    using ::cppgram::mtproto::tl::functions::bots_setBotMenuButton;
    using ::cppgram::mtproto::tl::functions::bots_setCustomVerification;
    using ::cppgram::mtproto::tl::functions::bots_setJoinChatResults;
    using ::cppgram::mtproto::tl::functions::bots_toggleUserEmojiStatusPermission;
    using ::cppgram::mtproto::tl::functions::bots_toggleUsername;
    using ::cppgram::mtproto::tl::functions::bots_updateStarRefProgram;
    using ::cppgram::mtproto::tl::functions::bots_updateUserEmojiStatus;

} // namespace cppgram::raw::bots
