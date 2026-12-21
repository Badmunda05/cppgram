// SPDX-License-Identifier: MIT
// CppGram stable public header — typed error hierarchy.
//
// All exceptions thrown by the public API are reachable through this header.
// Internal headers (errors.h, botapi105/errors.h, mtproto/errors.h) remain
// implementation details; this header re-exports the stable subset under the
// canonical namespaces cppgram::errors and cppgram::bot / cppgram::mtproto.
//
// Hierarchy:
//   std::exception
//   └── cppgram::errors::Error                 (base, categorised, with structured Context)
//       ├── cppgram::errors::ConfigError         — misconfiguration at startup
//       ├── cppgram::errors::NetworkError        — transport / TLS / HTTP failure
//       ├── cppgram::errors::ApiError            — Telegram Bot API error response (4xx/5xx)
//       ├── cppgram::errors::TimeoutError        — operation timed out
//       ├── cppgram::errors::FloodWaitError      — FLOOD_WAIT_N (holds seconds())
//       ├── cppgram::errors::AuthenticationError — credentials / 2FA / phone code
//       │   ├── cppgram::errors::AuthKeyUnregisteredError
//       │   ├── cppgram::errors::PasswordRequiredError
//       │   └── cppgram::errors::InvalidPhoneCodeError  (holds expired flag)
//       └── cppgram::errors::RpcError            — MTProto RPC error
//           ├── cppgram::errors::AlreadyParticipantError
//           ├── cppgram::errors::UserPrivacyRestrictedError
//           ├── cppgram::errors::PeerFloodError
//           ├── cppgram::errors::SlowModeWaitError       (holds seconds())
//           ├── cppgram::errors::ChatWriteForbiddenError
//           ├── cppgram::errors::AdminRequiredError
//           ├── cppgram::errors::PhoneNumberInvalidError
//           ├── cppgram::errors::UsernameInvalidError
//           └── cppgram::errors::DcMigrationError        (holds dc_id)
//               ├── cppgram::errors::FileMigrateError
//               └── cppgram::errors::PhoneMigrateError
#pragma once

#include "cppgram/errors.h"            // internal base — Category, Context, Error
#include "cppgram/botapi105/errors.h"  // botapi105::ApiError, TransportError, ConfigError

namespace cppgram::errors {

// Re-export core types that were already in cppgram/errors.h under this namespace.
// These are the ones consumers should catch.
using ::cppgram::errors::Category;   // NOLINT(misc-unused-using-decls)
using ::cppgram::errors::Context;    // NOLINT
using ::cppgram::errors::Error;      // NOLINT

// ---------------------------------------------------------------------------
// Bot API surface — mirrors botapi105::* but under cppgram::errors::
// ---------------------------------------------------------------------------

/// An error returned by the Telegram Bot API endpoint (HTTP 4xx / 5xx with
/// {"ok":false,"error_code":<n>,"description":"<msg>"}).
using ApiError       = ::cppgram::botapi105::ApiError;

/// Network, TLS or HTTP failure when calling the Telegram Bot API.
using BotNetworkError = ::cppgram::botapi105::TransportError;

/// Bad library configuration (token not set, conflicting options, …).
using ConfigError    = ::cppgram::botapi105::ConfigError;

} // namespace cppgram::errors

// ---------------------------------------------------------------------------
// Convenience aliases in cppgram::bot (stable public namespace for Bot API)
// ---------------------------------------------------------------------------
namespace cppgram::bot {
using ApiError     = ::cppgram::botapi105::ApiError;
using NetworkError = ::cppgram::botapi105::TransportError;
using ConfigError  = ::cppgram::botapi105::ConfigError;
} // namespace cppgram::bot

// ---------------------------------------------------------------------------
// MTProto RPC typed subclasses — available in cppgram::errors and cppgram::mtproto
// ---------------------------------------------------------------------------
namespace cppgram::errors {
// These are already defined in errors.h (included above). Re-declare as using
// for IDE discoverability and to make this header self-contained for MTProto consumers.
using ::cppgram::errors::RpcError;
using ::cppgram::errors::FloodWaitError;
using ::cppgram::errors::AlreadyParticipantError;
using ::cppgram::errors::UserPrivacyRestrictedError;
using ::cppgram::errors::PeerFloodError;
using ::cppgram::errors::SlowModeWaitError;
using ::cppgram::errors::ChatWriteForbiddenError;
using ::cppgram::errors::AdminRequiredError;
using ::cppgram::errors::AuthKeyUnregisteredError;
using ::cppgram::errors::PasswordRequiredError;
using ::cppgram::errors::InvalidPhoneCodeError;
using ::cppgram::errors::PhoneNumberInvalidError;
using ::cppgram::errors::UsernameInvalidError;
using ::cppgram::errors::DcMigrationError;
using ::cppgram::errors::FileMigrateError;
using ::cppgram::errors::PhoneMigrateError;
using ::cppgram::errors::classify_rpc_error;
} // namespace cppgram::errors

// ---------------------------------------------------------------------------
// Convenience aliases in cppgram::mtproto
// See also include/cppgram/mtproto/*.hpp for MTProto-specific error types.
// ---------------------------------------------------------------------------
// (MTProto RPC errors live in cppgram/mtproto/errors.h and are intentionally
//  not included here to keep the bot-only build path clean.)
