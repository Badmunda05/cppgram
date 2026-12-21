// SPDX-License-Identifier: MIT
// CppGram raw API — upload namespace functions.
//
// Auto-generated section: using-declarations for every upload_* function struct
// from cppgram::mtproto::tl::functions into cppgram::raw::upload.
// Source of truth: include/cppgram/mtproto/schema/api.h (TL generator output).
// Do not copy or translate code from this header; it is a thin alias layer.
//
// Usage:
//   #include <cppgram/raw/functions/upload.hpp>
//   cppgram::raw::upload::upload_someMethod req{};
//   auto result = client.invoke(req);
//
// Or with using namespace:
//   using namespace cppgram::raw::upload;
#pragma once
#include <cppgram/mtproto/schema/api.h>

namespace cppgram::raw::upload {
    using ::cppgram::mtproto::tl::functions::upload_getCdnFile;
    using ::cppgram::mtproto::tl::functions::upload_getCdnFileHashes;
    using ::cppgram::mtproto::tl::functions::upload_getFile;
    using ::cppgram::mtproto::tl::functions::upload_getFileHashes;
    using ::cppgram::mtproto::tl::functions::upload_getWebFile;
    using ::cppgram::mtproto::tl::functions::upload_reuploadCdnFile;
    using ::cppgram::mtproto::tl::functions::upload_saveBigFilePart;
    using ::cppgram::mtproto::tl::functions::upload_saveFilePart;

} // namespace cppgram::raw::upload
