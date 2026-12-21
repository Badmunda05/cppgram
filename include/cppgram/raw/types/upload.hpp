// SPDX-License-Identifier: MIT
// CppGram raw API — upload namespace types.
//
// Using-declarations for every upload_* / upload[A-Z]* type struct from
// cppgram::mtproto::tl::types into cppgram::raw::upload::types.
// Source of truth: include/cppgram/mtproto/schema/api.h (TL generator output).
#pragma once
#include <cppgram/mtproto/schema/api.h>

namespace cppgram::raw::upload::types {
    using ::cppgram::mtproto::tl::types::upload_cdnFile;
    using ::cppgram::mtproto::tl::types::upload_cdnFileReuploadNeeded;
    using ::cppgram::mtproto::tl::types::upload_file;
    using ::cppgram::mtproto::tl::types::upload_fileCdnRedirect;
    using ::cppgram::mtproto::tl::types::upload_webFile;

} // namespace cppgram::raw::upload::types
