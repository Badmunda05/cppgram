// SPDX-License-Identifier: MIT
// CppGram raw API — photos namespace functions.
//
// Auto-generated section: using-declarations for every photos_* function struct
// from cppgram::mtproto::tl::functions into cppgram::raw::photos.
// Source of truth: include/cppgram/mtproto/schema/api.h (TL generator output).
// Do not copy or translate code from this header; it is a thin alias layer.
//
// Usage:
//   #include <cppgram/raw/functions/photos.hpp>
//   cppgram::raw::photos::photos_someMethod req{};
//   auto result = client.invoke(req);
//
// Or with using namespace:
//   using namespace cppgram::raw::photos;
#pragma once
#include <cppgram/mtproto/schema/api.h>

namespace cppgram::raw::photos {
    using ::cppgram::mtproto::tl::functions::photos_deletePhotos;
    using ::cppgram::mtproto::tl::functions::photos_getUserPhotos;
    using ::cppgram::mtproto::tl::functions::photos_updateProfilePhoto;
    using ::cppgram::mtproto::tl::functions::photos_uploadContactProfilePhoto;
    using ::cppgram::mtproto::tl::functions::photos_uploadProfilePhoto;

} // namespace cppgram::raw::photos
