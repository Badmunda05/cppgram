// SPDX-License-Identifier: MIT
// CppGram public MTProto session interface.
//
// Session strings contain sensitive authentication credentials.
// Store them securely and never publish them.
//
// Export: client.export_session_string()
// Restore: ClientOptions::session_string

#pragma once

#include <string>
#include "cppgram/session_string.h"
#include "cppgram/auth_state.h"

namespace cppgram {

using SessionString = std::string;

namespace mtproto {

using SessionString = ::cppgram::SessionString;
using AuthState = ::cppgram::AuthState;
using ::cppgram::encode_session_string;
using ::cppgram::decode_session_string;

} // namespace mtproto
} // namespace cppgram
