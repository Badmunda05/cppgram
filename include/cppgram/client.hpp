// SPDX-License-Identifier: MIT
// CppGram stable public header — MTProto client interface.
//
// Wraps the internal cppgram::Client in the stable cppgram::mtproto namespace.
// Use this header when building an MTProto-aware application that talks to
// Telegram's MTProto API directly (user sessions, groups, channels, calls, …).
//
// For Bot-API-only bots include <cppgram/bot.hpp> instead; it does not need
// this header and avoids pulling in the full MTProto type graph.
//
// Example:
//   #include <cppgram/client.hpp>
//   cppgram::mtproto::Client client{config};
//   client.connect();
#pragma once

#include "cppgram/client.h"      // internal implementation
#include "cppgram/session.hpp"
#include "cppgram/errors.hpp"
#include "cppgram/proxy.hpp"
#include "cppgram/version.hpp"

namespace cppgram::mtproto {

/// Stable alias: the MTProto layer 233 client.
/// For the full interface see include/cppgram/client.h.
using Client = ::cppgram::Client;

} // namespace cppgram::mtproto

namespace cppgram {
/// Top-level alias for the MTProto client.
using MtprotoClient = ::cppgram::Client;
} // namespace cppgram
