// SPDX-License-Identifier: MIT
// CppGram stable public header — raw MTProto RPC access.
//
// Include this header to call arbitrary MTProto layer 233 methods directly,
// bypass the high-level client, or inspect raw TL-serialised payloads.
//
// Two access styles:
//
//   Style 1 — per-namespace headers (preferred, faster compile):
//     #include <cppgram/raw/functions/messages.hpp>
//     cppgram::raw::messages::messages_sendMessage req{};
//
//   Style 2 — full flat namespace (matches pre-Phase-A style):
//     #include <cppgram/raw.hpp>
//     auto req = cppgram::mtproto::tl::functions::messages_sendMessage{};
//     // or via alias:
//     auto req = cppgram::raw::tl::functions::messages_sendMessage{};
//
// NOTE: This header pulls in the full generated schema (~29k lines). Prefer
// per-namespace headers in translation units that only need one namespace.
#pragma once

#include "cppgram/client.h"
#include "cppgram/mtproto/schema/api.h"

// Per-namespace categorized headers (Phase A — advanced-client-api)
#include "cppgram/raw/functions.hpp"
#include "cppgram/raw/types.hpp"

namespace cppgram::mtproto {

/// Namespace alias: cppgram::mtproto::schema → cppgram::mtproto::tl
/// Preserves compatibility with code written against the pre-Phase-A stub.
namespace schema = ::cppgram::mtproto::tl;

} // namespace cppgram::mtproto

namespace cppgram {
// Pull raw client into top-level for forward-compatibility.
using RawClient = ::cppgram::Client;
} // namespace cppgram

/// Convenience alias for the full raw TL namespace.
/// Usage: cppgram::raw::tl::functions::messages_sendMessage
namespace cppgram::raw {
namespace tl = ::cppgram::mtproto::tl;
} // namespace cppgram::raw
