// SPDX-License-Identifier: MIT
// CppGram stable public header — Bot API 10.5 bot interface.
//
// This is the primary entry point for Bot API bots. It wraps the internal
// cppgram::botapi105 implementation under the stable cppgram::bot namespace.
//
// Example:
//   #include <cppgram/bot.hpp>
//
//   int main() {
//       cppgram::bot::BotOptions opts;
//       opts.client.token = std::getenv("BOT_TOKEN");
//       cppgram::bot::Bot bot{std::move(opts)};
//
//       bot.dispatcher().on_message([](const cppgram::bot::Message& m) {
//           std::printf("got: %s\n", m.text ? m.text->c_str() : "(no text)");
//       });
//
//       bot.run_polling();   // blocks until stop() is called
//   }
#pragma once

#include "cppgram/botapi105/bot.h"
#include "cppgram/botapi105/client.h"
#include "cppgram/botapi105/dispatch.h"
#include "cppgram/botapi105/poll.h"

#include "cppgram/errors.hpp"
#include "cppgram/types.hpp"
#include "cppgram/handlers.hpp"
#include "cppgram/filters.hpp"
#include "cppgram/proxy.hpp"
#include "cppgram/version.hpp"

namespace cppgram::bot {

// ---------------------------------------------------------------------------
// Config types
// ---------------------------------------------------------------------------

/// Configuration for the Bot API HTTP client (token, base URL, proxy, TLS, …).
using ClientConfig  = ::cppgram::botapi105::ClientConfig;

/// Bot lifecycle options: combines ClientConfig with polling config and logger.
using BotOptions    = ::cppgram::botapi105::BotOptions;

/// Polling-specific options (timeout, limit, allowed updates, …).
using PollingOptions = ::cppgram::botapi105::PollingOptions;

// ---------------------------------------------------------------------------
// Core classes
// ---------------------------------------------------------------------------

/// Bot API 10.5 HTTP client. Use this to call Telegram methods directly.
using Client        = ::cppgram::botapi105::Client;

/// Update dispatcher: register handlers by update type.
using Dispatcher    = ::cppgram::botapi105::Dispatcher;

/// High-level bot: owns a Client and a Dispatcher, manages the polling loop.
using Bot           = ::cppgram::botapi105::Bot;

} // namespace cppgram::bot

// Also available directly under cppgram:: for one-liner includes.
namespace cppgram {
using Bot        = ::cppgram::botapi105::Bot;
using BotOptions = ::cppgram::botapi105::BotOptions;
} // namespace cppgram
