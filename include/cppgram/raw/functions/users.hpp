// SPDX-License-Identifier: MIT
// CppGram raw API — users namespace functions.
//
// Auto-generated section: using-declarations for every users_* function struct
// from cppgram::mtproto::tl::functions into cppgram::raw::users.
// Source of truth: include/cppgram/mtproto/schema/api.h (TL generator output).
// Do not copy or translate code from this header; it is a thin alias layer.
//
// Usage:
//   #include <cppgram/raw/functions/users.hpp>
//   cppgram::raw::users::users_someMethod req{};
//   auto result = client.invoke(req);
//
// Or with using namespace:
//   using namespace cppgram::raw::users;
#pragma once
#include <cppgram/mtproto/schema/api.h>

namespace cppgram::raw::users {
    using ::cppgram::mtproto::tl::functions::users_getFullUser;
    using ::cppgram::mtproto::tl::functions::users_getRequirementsToContact;
    using ::cppgram::mtproto::tl::functions::users_getSavedMusic;
    using ::cppgram::mtproto::tl::functions::users_getSavedMusicByID;
    using ::cppgram::mtproto::tl::functions::users_getUsers;
    using ::cppgram::mtproto::tl::functions::users_setSecureValueErrors;
    using ::cppgram::mtproto::tl::functions::users_suggestBirthday;

} // namespace cppgram::raw::users
