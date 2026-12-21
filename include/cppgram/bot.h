// SPDX-License-Identifier: MIT
// Umbrella header for the CppGram Bot API layer.
//
// This header forwards to the Bot API 10.5 layer (namespace cppgram::botapi105).
//
// Migration guide: replace
//   #include <cppgram/bot.h>
//   cppgram::bot::Bot / cppgram::bot::Api / cppgram::bot::Message / ...
// with:
//   #include <cppgram/botapi105/botapi105.h>
//   cppgram::botapi105::Bot / cppgram::botapi105::Client / cppgram::botapi105::Message / ...
//
// See docs/API_MIGRATION_GUIDE.md for the full API mapping.
#pragma once

#include "cppgram/botapi105/botapi105.h"
