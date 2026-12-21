// SPDX-License-Identifier: MIT
// CppGram — umbrella public header.
//
// Including this single header brings in the full stable public API surface.
// For compilation-time-sensitive translation units, prefer targeted includes:
//
//   #include <cppgram/bot.hpp>      — Bot API only (no MTProto types)
//   #include <cppgram/client.hpp>   — MTProto client only
//   #include <cppgram/version.hpp>  — version constants (header-only, no deps)
//   #include <cppgram/errors.hpp>   — error types only
//
// Stable namespaces:
//   cppgram          — top-level convenience aliases
//   cppgram::bot     — Bot API 10.5 (wraps cppgram::botapi105)
//   cppgram::mtproto — MTProto layer 233 (wraps internal mtproto headers)
//   cppgram::errors  — typed exception hierarchy
//   cppgram::types   — message / update types
//   cppgram::filters — composable update filters
//   cppgram::media   — file upload/download descriptors
//
// Unstable (internal, may change between minor releases):
//   cppgram::botapi105   — internal Bot API 10.5 implementation namespace
//   cppgram::mtproto::schema — generated TL types (avoid unless using raw.hpp)
#pragma once

#include "cppgram/version.hpp"
#include "cppgram/errors.hpp"
#include "cppgram/types.hpp"
#include "cppgram/handlers.hpp"
#include "cppgram/filters.hpp"
#include "cppgram/proxy.hpp"
#include "cppgram/media.hpp"
#include "cppgram/bot.hpp"
#include "cppgram/session.hpp"
// client.hpp and raw.hpp are intentionally NOT included here: they pull in the
// full MTProto type graph which is expensive. Include them explicitly when needed.
