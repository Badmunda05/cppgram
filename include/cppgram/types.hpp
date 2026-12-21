// SPDX-License-Identifier: MIT
// CppGram stable public header — Bot API 10.5 message / update types.
//
// Consumers should include this header rather than the internal
// cppgram/botapi105/types_manual.h or generated headers.
//
// All types are aliased under cppgram::types and also available directly
// in the cppgram::bot namespace for conciseness.
//
// Example:
//   #include <cppgram/types.hpp>
//   void on_message(const cppgram::bot::Message& msg) { … }
#pragma once

#include "cppgram/botapi105/generated/schema_types.h"

#include "cppgram/botapi105/types_manual.h"

namespace cppgram::types {

// Core update and message types from Bot API 10.5.
using Update   = ::cppgram::botapi105::Update;
using Message  = ::cppgram::botapi105::Message;
using User     = ::cppgram::botapi105::User;
using Chat     = ::cppgram::botapi105::Chat;
using CallbackQuery = ::cppgram::botapi105::CallbackQuery;
using InlineQuery   = ::cppgram::botapi105::InlineQuery;

} // namespace cppgram::types

// Also available under cppgram::bot for ergonomics.
namespace cppgram::bot {

using Update        = ::cppgram::botapi105::Update;
using Message       = ::cppgram::botapi105::Message;
using User          = ::cppgram::botapi105::User;
using Chat          = ::cppgram::botapi105::Chat;
using CallbackQuery = ::cppgram::botapi105::CallbackQuery;
using InlineQuery   = ::cppgram::botapi105::InlineQuery;

} // namespace cppgram::bot
