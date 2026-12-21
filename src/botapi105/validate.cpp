// SPDX-License-Identifier: MIT
#include "cppgram/botapi105/validate.h"

#include <cstddef>
#include <string>

#include "cppgram/botapi105/errors.h"

namespace cppgram::botapi105 {
namespace {

bool starts_with(const std::string& s, const std::string& prefix) {
    return s.size() >= prefix.size() && s.compare(0, prefix.size(), prefix) == 0;
}

// True when the URL has a scheme prefix and at least one character after it.
bool has_body_after(const std::string& url, const std::string& scheme) {
    return starts_with(url, scheme) && url.size() > scheme.size();
}

std::string where(std::size_t row, std::size_t column) {
    return "inline keyboard button at row " + std::to_string(row + 1) + ", column " + std::to_string(column + 1);
}

// Counts the action fields of one button. Returns the number and records whether a first-position-only action is set.
int count_actions(const InlineKeyboardButton& b, bool& first_only_action) {
    int actions = 0;
    first_only_action = false;
    if (b.url) ++actions;
    if (b.callback_data) ++actions;
    if (b.web_app) ++actions;
    if (b.login_url) ++actions;
    if (b.switch_inline_query) ++actions;
    if (b.switch_inline_query_current_chat) ++actions;
    if (b.switch_inline_query_chosen_chat) ++actions;
    if (b.copy_text) ++actions;
    if (b.disabled) {
        ++actions;  // the spec lists disabled among the type fields (its example uses type="disabled")
    }
    if (b.callback_game) {
        ++actions;
        first_only_action = true;
    }
    if (b.pay && *b.pay) {
        ++actions;
        first_only_action = true;
    }
    return actions;
}

}  // namespace

std::size_t count_code_points(const std::string& utf8) noexcept {
    std::size_t count = 0;
    for (const char c : utf8) {
        // Continuation bytes are 10xxxxxx. Every other byte starts a code point.
        if ((static_cast<unsigned char>(c) & 0xC0) != 0x80) {
            ++count;
        }
    }
    return count;
}

bool is_valid_callback_data(const std::string& data) noexcept {
    return !data.empty() && data.size() <= 64;
}

bool is_https_url(const std::string& url) noexcept {
    return has_body_after(url, "https://");
}

bool is_valid_button_url(const std::string& url) noexcept {
    return has_body_after(url, "https://") || has_body_after(url, "http://") || has_body_after(url, "tg://");
}

void validate_inline_keyboard(const InlineKeyboardMarkup& markup) {
    for (std::size_t row = 0; row < markup.inline_keyboard.size(); ++row) {
        const auto& buttons = markup.inline_keyboard[row];
        for (std::size_t column = 0; column < buttons.size(); ++column) {
            const auto& button_ptr = buttons[column];
            if (!button_ptr) {
                throw ValidationError(where(row, column) + ": the button is null");
            }
            const InlineKeyboardButton& b = *button_ptr;
            const std::string place = where(row, column);

            if (b.text.empty()) {
                throw ValidationError(place + ": text is empty");
            }
            if (b.style && *b.style != "danger" && *b.style != "success" && *b.style != "primary") {
                throw ValidationError(place + ": style must be danger, success or primary");
            }

            bool first_only = false;
            const int actions = count_actions(b, first_only);
            if (actions != 1) {
                throw ValidationError(place + ": exactly one action field must be set, found " + std::to_string(actions));
            }
            if (first_only && !(row == 0 && column == 0)) {
                throw ValidationError(place + ": callback_game and pay buttons must be the first button of the first row");
            }

            if (b.callback_data && !is_valid_callback_data(*b.callback_data)) {
                throw ValidationError(place + ": callback_data must be 1 to 64 bytes");
            }
            if (b.url && !is_valid_button_url(*b.url)) {
                throw ValidationError(place + ": url must be an HTTP, HTTPS or tg:// URL");
            }
            if (b.login_url && !is_https_url(b.login_url->url)) {
                throw ValidationError(place + ": login_url.url must be an HTTPS URL");
            }
            if (b.web_app && !is_https_url(b.web_app->url)) {
                throw ValidationError(place + ": web_app.url must be an HTTPS URL");
            }
            if (b.copy_text) {
                const std::size_t length = count_code_points(b.copy_text->text);
                if (length < 1 || length > 256) {
                    throw ValidationError(place + ": copy_text.text must be 1 to 256 characters");
                }
            }
        }
    }
}

}  // namespace cppgram::botapi105
