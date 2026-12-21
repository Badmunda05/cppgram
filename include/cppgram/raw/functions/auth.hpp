// SPDX-License-Identifier: MIT
// CppGram raw API — auth namespace functions.
//
// Auto-generated section: using-declarations for every auth_* function struct
// from cppgram::mtproto::tl::functions into cppgram::raw::auth.
// Source of truth: include/cppgram/mtproto/schema/api.h (TL generator output).
// Do not copy or translate code from this header; it is a thin alias layer.
//
// Usage:
//   #include <cppgram/raw/functions/auth.hpp>
//   cppgram::raw::auth::auth_someMethod req{};
//   auto result = client.invoke(req);
//
// Or with using namespace:
//   using namespace cppgram::raw::auth;
#pragma once
#include <cppgram/mtproto/schema/api.h>

namespace cppgram::raw::auth {
    using ::cppgram::mtproto::tl::functions::auth_acceptLoginToken;
    using ::cppgram::mtproto::tl::functions::auth_bindTempAuthKey;
    using ::cppgram::mtproto::tl::functions::auth_cancelCode;
    using ::cppgram::mtproto::tl::functions::auth_cancelWebTokenAuthorization;
    using ::cppgram::mtproto::tl::functions::auth_checkPaidAuth;
    using ::cppgram::mtproto::tl::functions::auth_checkPassword;
    using ::cppgram::mtproto::tl::functions::auth_checkRecoveryPassword;
    using ::cppgram::mtproto::tl::functions::auth_dropTempAuthKeys;
    using ::cppgram::mtproto::tl::functions::auth_exportAuthorization;
    using ::cppgram::mtproto::tl::functions::auth_exportLoginToken;
    using ::cppgram::mtproto::tl::functions::auth_finishFirebasePnvLogin;
    using ::cppgram::mtproto::tl::functions::auth_finishPasskeyLogin;
    using ::cppgram::mtproto::tl::functions::auth_firebasePnvSignUp;
    using ::cppgram::mtproto::tl::functions::auth_importAuthorization;
    using ::cppgram::mtproto::tl::functions::auth_importBotAuthorization;
    using ::cppgram::mtproto::tl::functions::auth_importLoginToken;
    using ::cppgram::mtproto::tl::functions::auth_importWebTokenAuthorization;
    using ::cppgram::mtproto::tl::functions::auth_initFirebasePnvLogin;
    using ::cppgram::mtproto::tl::functions::auth_initPasskeyLogin;
    using ::cppgram::mtproto::tl::functions::auth_logOut;
    using ::cppgram::mtproto::tl::functions::auth_recoverPassword;
    using ::cppgram::mtproto::tl::functions::auth_reportMissingCode;
    using ::cppgram::mtproto::tl::functions::auth_requestFirebaseSms;
    using ::cppgram::mtproto::tl::functions::auth_requestPasswordRecovery;
    using ::cppgram::mtproto::tl::functions::auth_resendCode;
    using ::cppgram::mtproto::tl::functions::auth_resetAuthorizations;
    using ::cppgram::mtproto::tl::functions::auth_resetLoginEmail;
    using ::cppgram::mtproto::tl::functions::auth_sendCode;
    using ::cppgram::mtproto::tl::functions::auth_signIn;
    using ::cppgram::mtproto::tl::functions::auth_signUp;

} // namespace cppgram::raw::auth
