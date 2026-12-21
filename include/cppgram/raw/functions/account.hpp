// SPDX-License-Identifier: MIT
// CppGram raw API — account namespace functions.
//
// Auto-generated section: using-declarations for every account_* function struct
// from cppgram::mtproto::tl::functions into cppgram::raw::account.
// Source of truth: include/cppgram/mtproto/schema/api.h (TL generator output).
// Do not copy or translate code from this header; it is a thin alias layer.
//
// Usage:
//   #include <cppgram/raw/functions/account.hpp>
//   cppgram::raw::account::account_someMethod req{};
//   auto result = client.invoke(req);
//
// Or with using namespace:
//   using namespace cppgram::raw::account;
#pragma once
#include <cppgram/mtproto/schema/api.h>

namespace cppgram::raw::account {
    using ::cppgram::mtproto::tl::functions::account_acceptAuthorization;
    using ::cppgram::mtproto::tl::functions::account_cancelPasswordEmail;
    using ::cppgram::mtproto::tl::functions::account_changeAuthorizationSettings;
    using ::cppgram::mtproto::tl::functions::account_changePhone;
    using ::cppgram::mtproto::tl::functions::account_checkUsername;
    using ::cppgram::mtproto::tl::functions::account_clearRecentEmojiStatuses;
    using ::cppgram::mtproto::tl::functions::account_confirmBotConnection;
    using ::cppgram::mtproto::tl::functions::account_confirmPasswordEmail;
    using ::cppgram::mtproto::tl::functions::account_confirmPhone;
    using ::cppgram::mtproto::tl::functions::account_createBusinessChatLink;
    using ::cppgram::mtproto::tl::functions::account_createTheme;
    using ::cppgram::mtproto::tl::functions::account_declinePasswordReset;
    using ::cppgram::mtproto::tl::functions::account_deleteAccount;
    using ::cppgram::mtproto::tl::functions::account_deleteAutoSaveExceptions;
    using ::cppgram::mtproto::tl::functions::account_deleteBusinessChatLink;
    using ::cppgram::mtproto::tl::functions::account_deletePasskey;
    using ::cppgram::mtproto::tl::functions::account_deleteSecureValue;
    using ::cppgram::mtproto::tl::functions::account_deleteWebBrowserSettingsExceptions;
    using ::cppgram::mtproto::tl::functions::account_disablePeerConnectedBot;
    using ::cppgram::mtproto::tl::functions::account_editBusinessChatLink;
    using ::cppgram::mtproto::tl::functions::account_finishTakeoutSession;
    using ::cppgram::mtproto::tl::functions::account_getAccountTTL;
    using ::cppgram::mtproto::tl::functions::account_getAllSecureValues;
    using ::cppgram::mtproto::tl::functions::account_getAuthorizationForm;
    using ::cppgram::mtproto::tl::functions::account_getAuthorizations;
    using ::cppgram::mtproto::tl::functions::account_getAutoDownloadSettings;
    using ::cppgram::mtproto::tl::functions::account_getAutoSaveSettings;
    using ::cppgram::mtproto::tl::functions::account_getBotBusinessConnection;
    using ::cppgram::mtproto::tl::functions::account_getBusinessChatLinks;
    using ::cppgram::mtproto::tl::functions::account_getChannelDefaultEmojiStatuses;
    using ::cppgram::mtproto::tl::functions::account_getChannelRestrictedStatusEmojis;
    using ::cppgram::mtproto::tl::functions::account_getChatThemes;
    using ::cppgram::mtproto::tl::functions::account_getCollectibleEmojiStatuses;
    using ::cppgram::mtproto::tl::functions::account_getConnectedBots;
    using ::cppgram::mtproto::tl::functions::account_getContactSignUpNotification;
    using ::cppgram::mtproto::tl::functions::account_getContentSettings;
    using ::cppgram::mtproto::tl::functions::account_getDefaultBackgroundEmojis;
    using ::cppgram::mtproto::tl::functions::account_getDefaultEmojiStatuses;
    using ::cppgram::mtproto::tl::functions::account_getDefaultGroupPhotoEmojis;
    using ::cppgram::mtproto::tl::functions::account_getDefaultProfilePhotoEmojis;
    using ::cppgram::mtproto::tl::functions::account_getGlobalPrivacySettings;
    using ::cppgram::mtproto::tl::functions::account_getMultiWallPapers;
    using ::cppgram::mtproto::tl::functions::account_getNotifyExceptions;
    using ::cppgram::mtproto::tl::functions::account_getNotifySettings;
    using ::cppgram::mtproto::tl::functions::account_getPaidMessagesRevenue;
    using ::cppgram::mtproto::tl::functions::account_getPasskeys;
    using ::cppgram::mtproto::tl::functions::account_getPassword;
    using ::cppgram::mtproto::tl::functions::account_getPasswordSettings;
    using ::cppgram::mtproto::tl::functions::account_getPrivacy;
    using ::cppgram::mtproto::tl::functions::account_getReactionsNotifySettings;
    using ::cppgram::mtproto::tl::functions::account_getRecentEmojiStatuses;
    using ::cppgram::mtproto::tl::functions::account_getSavedMusicIds;
    using ::cppgram::mtproto::tl::functions::account_getSavedRingtones;
    using ::cppgram::mtproto::tl::functions::account_getSecureValue;
    using ::cppgram::mtproto::tl::functions::account_getTheme;
    using ::cppgram::mtproto::tl::functions::account_getThemes;
    using ::cppgram::mtproto::tl::functions::account_getTmpPassword;
    using ::cppgram::mtproto::tl::functions::account_getUniqueGiftChatThemes;
    using ::cppgram::mtproto::tl::functions::account_getWallPaper;
    using ::cppgram::mtproto::tl::functions::account_getWallPapers;
    using ::cppgram::mtproto::tl::functions::account_getWebAuthorizations;
    using ::cppgram::mtproto::tl::functions::account_getWebBrowserSettings;
    using ::cppgram::mtproto::tl::functions::account_initPasskeyRegistration;
    using ::cppgram::mtproto::tl::functions::account_initTakeoutSession;
    using ::cppgram::mtproto::tl::functions::account_installTheme;
    using ::cppgram::mtproto::tl::functions::account_installWallPaper;
    using ::cppgram::mtproto::tl::functions::account_invalidateSignInCodes;
    using ::cppgram::mtproto::tl::functions::account_registerDevice;
    using ::cppgram::mtproto::tl::functions::account_registerPasskey;
    using ::cppgram::mtproto::tl::functions::account_reorderUsernames;
    using ::cppgram::mtproto::tl::functions::account_reportPeer;
    using ::cppgram::mtproto::tl::functions::account_reportProfilePhoto;
    using ::cppgram::mtproto::tl::functions::account_resendPasswordEmail;
    using ::cppgram::mtproto::tl::functions::account_resetAuthorization;
    using ::cppgram::mtproto::tl::functions::account_resetNotifySettings;
    using ::cppgram::mtproto::tl::functions::account_resetPassword;
    using ::cppgram::mtproto::tl::functions::account_resetWallPapers;
    using ::cppgram::mtproto::tl::functions::account_resetWebAuthorization;
    using ::cppgram::mtproto::tl::functions::account_resetWebAuthorizations;
    using ::cppgram::mtproto::tl::functions::account_resolveBusinessChatLink;
    using ::cppgram::mtproto::tl::functions::account_saveAutoDownloadSettings;
    using ::cppgram::mtproto::tl::functions::account_saveAutoSaveSettings;
    using ::cppgram::mtproto::tl::functions::account_saveMusic;
    using ::cppgram::mtproto::tl::functions::account_saveRingtone;
    using ::cppgram::mtproto::tl::functions::account_saveSecureValue;
    using ::cppgram::mtproto::tl::functions::account_saveTheme;
    using ::cppgram::mtproto::tl::functions::account_saveWallPaper;
    using ::cppgram::mtproto::tl::functions::account_sendChangePhoneCode;
    using ::cppgram::mtproto::tl::functions::account_sendConfirmPhoneCode;
    using ::cppgram::mtproto::tl::functions::account_sendVerifyEmailCode;
    using ::cppgram::mtproto::tl::functions::account_sendVerifyPhoneCode;
    using ::cppgram::mtproto::tl::functions::account_setAccountTTL;
    using ::cppgram::mtproto::tl::functions::account_setAuthorizationTTL;
    using ::cppgram::mtproto::tl::functions::account_setContactSignUpNotification;
    using ::cppgram::mtproto::tl::functions::account_setContentSettings;
    using ::cppgram::mtproto::tl::functions::account_setGlobalPrivacySettings;
    using ::cppgram::mtproto::tl::functions::account_setMainProfileTab;
    using ::cppgram::mtproto::tl::functions::account_setPrivacy;
    using ::cppgram::mtproto::tl::functions::account_setReactionsNotifySettings;
    using ::cppgram::mtproto::tl::functions::account_toggleConnectedBotPaused;
    using ::cppgram::mtproto::tl::functions::account_toggleNoPaidMessagesException;
    using ::cppgram::mtproto::tl::functions::account_toggleSponsoredMessages;
    using ::cppgram::mtproto::tl::functions::account_toggleUsername;
    using ::cppgram::mtproto::tl::functions::account_toggleWebBrowserSettingsException;
    using ::cppgram::mtproto::tl::functions::account_unregisterDevice;
    using ::cppgram::mtproto::tl::functions::account_updateBirthday;
    using ::cppgram::mtproto::tl::functions::account_updateBusinessAwayMessage;
    using ::cppgram::mtproto::tl::functions::account_updateBusinessGreetingMessage;
    using ::cppgram::mtproto::tl::functions::account_updateBusinessIntro;
    using ::cppgram::mtproto::tl::functions::account_updateBusinessLocation;
    using ::cppgram::mtproto::tl::functions::account_updateBusinessWorkHours;
    using ::cppgram::mtproto::tl::functions::account_updateColor;
    using ::cppgram::mtproto::tl::functions::account_updateConnectedBot;
    using ::cppgram::mtproto::tl::functions::account_updateDeviceLocked;
    using ::cppgram::mtproto::tl::functions::account_updateEmojiStatus;
    using ::cppgram::mtproto::tl::functions::account_updateNotifySettings;
    using ::cppgram::mtproto::tl::functions::account_updatePasswordSettings;
    using ::cppgram::mtproto::tl::functions::account_updatePersonalChannel;
    using ::cppgram::mtproto::tl::functions::account_updateProfile;
    using ::cppgram::mtproto::tl::functions::account_updateStatus;
    using ::cppgram::mtproto::tl::functions::account_updateTheme;
    using ::cppgram::mtproto::tl::functions::account_updateUsername;
    using ::cppgram::mtproto::tl::functions::account_updateWebBrowserSettings;
    using ::cppgram::mtproto::tl::functions::account_uploadRingtone;
    using ::cppgram::mtproto::tl::functions::account_uploadTheme;
    using ::cppgram::mtproto::tl::functions::account_uploadWallPaper;
    using ::cppgram::mtproto::tl::functions::account_verifyEmail;
    using ::cppgram::mtproto::tl::functions::account_verifyPhone;

} // namespace cppgram::raw::account
