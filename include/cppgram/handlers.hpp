// SPDX-License-Identifier: MIT
// CppGram stable public header — update handler typedefs.
//
// Handler types are std::function wrappers matching the signatures accepted
// by cppgram::Bot::on_message(), on_callback_query(), on_inline_query(), etc.
//
// Example:
//   #include <cppgram/handlers.hpp>
//   cppgram::bot::MessageHandler h = [](const cppgram::bot::Message& m) { … };
#pragma once

#include <functional>

#include "cppgram/types.hpp"

namespace cppgram::bot {

/// Called for every incoming Message (or edited_message / channel_post).
using MessageHandler       = std::function<void(const Message&)>;

/// Called for every CallbackQuery (inline keyboard button press).
using CallbackQueryHandler = std::function<void(const CallbackQuery&)>;

/// Called for every InlineQuery.
using InlineQueryHandler   = std::function<void(const InlineQuery&)>;

/// Called for every raw Update not matched by a more specific handler.
using UpdateHandler        = std::function<void(const Update&)>;

} // namespace cppgram::bot

namespace cppgram {
// Top-level aliases for the most common handlers.
using MessageHandler       = bot::MessageHandler;
using CallbackQueryHandler = bot::CallbackQueryHandler;
using UpdateHandler        = bot::UpdateHandler;
} // namespace cppgram
