// SPDX-License-Identifier: MIT
// Checks of the Bot API 10.5 specification that can be made before a request is sent.
#pragma once

#include <cstddef>
#include <string>

#include "cppgram/botapi105/generated/schema_types.h"

namespace cppgram::botapi105 {

// Validates an inline keyboard against the Bot API 10.5 rules for InlineKeyboardMarkup and InlineKeyboardButton.
// Throws ValidationError with a message that names the row and column. Returns normally when every rule holds.
//
// Rules checked (from the specification text):
//  - every button is present (not null) and has text;
//  - exactly one type field is set: url, callback_data, web_app, login_url, switch_inline_query,
//    switch_inline_query_current_chat, switch_inline_query_chosen_chat, copy_text, callback_game, pay (only when true)
//    or disabled. The fields text, icon_custom_emoji_id and style are not type fields. This follows the specification
//    sentence "Exactly one of the fields other than text, icon_custom_emoji_id, and style must be used". Decision
//    D-DISABLED (resolved from the spec) is recorded in docs/historical/BOT_API_10_5_MIGRATION_CHECKLIST.md;
//  - callback_data is 1 to 64 bytes;
//  - url is an HTTP, HTTPS or tg:// URL;
//  - login_url.url and web_app.url are HTTPS URLs;
//  - copy_text.text is 1 to 256 characters (Unicode code points);
//  - style, when set, is one of "danger", "success" or "primary";
//  - callback_game and pay buttons are the first button of the first row.
void validate_inline_keyboard(const InlineKeyboardMarkup& markup);

// Individual predicates, exposed for tests and for callers that build buttons incrementally.
bool is_valid_callback_data(const std::string& data) noexcept;
bool is_valid_button_url(const std::string& url) noexcept;
bool is_https_url(const std::string& url) noexcept;
std::size_t count_code_points(const std::string& utf8) noexcept;

}  // namespace cppgram::botapi105
