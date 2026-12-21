// SPDX-License-Identifier: MIT
// Inline keyboard validation tests. NOT COMPILED OR RUN in this phase.
#include <gtest/gtest.h>

#include <memory>
#include <string>

#include "cppgram/botapi105/botapi105.h"
#include "cppgram/botapi105/validate.h"

using namespace cppgram::botapi105;

namespace {

std::shared_ptr<InlineKeyboardButton> callback(const std::string& text, const std::string& data) {
    auto b = std::make_shared<InlineKeyboardButton>();
    b->text = text;
    b->callback_data = data;
    return b;
}

InlineKeyboardMarkup one_button(std::shared_ptr<InlineKeyboardButton> b) {
    InlineKeyboardMarkup m;
    m.inline_keyboard = {{b}};
    return m;
}

}  // namespace

TEST(InlineKeyboard, ValidCallbackButtonPasses) {
    EXPECT_NO_THROW(validate_inline_keyboard(one_button(callback("ok", "yes"))));
}

TEST(InlineKeyboard, NullButtonIsRejected) {
    InlineKeyboardMarkup m;
    m.inline_keyboard = {{nullptr}};
    EXPECT_THROW(validate_inline_keyboard(m), ValidationError);
}

TEST(InlineKeyboard, EmptyTextIsRejected) {
    EXPECT_THROW(validate_inline_keyboard(one_button(callback("", "yes"))), ValidationError);
}

TEST(InlineKeyboard, TwoActionsAreRejected) {
    auto b = callback("x", "yes");
    b->url = "https://example.com";
    EXPECT_THROW(validate_inline_keyboard(one_button(b)), ValidationError);
}

TEST(InlineKeyboard, NoActionIsRejected) {
    auto b = std::make_shared<InlineKeyboardButton>();
    b->text = "nothing";
    EXPECT_THROW(validate_inline_keyboard(one_button(b)), ValidationError);
}

TEST(InlineKeyboard, CallbackDataLimitIs64Bytes) {
    EXPECT_NO_THROW(validate_inline_keyboard(one_button(callback("x", std::string(64, 'a')))));
    EXPECT_THROW(validate_inline_keyboard(one_button(callback("x", std::string(65, 'a')))), ValidationError);
    EXPECT_THROW(validate_inline_keyboard(one_button(callback("x", ""))), ValidationError);
}

TEST(InlineKeyboard, UrlSchemesAreLimited) {
    auto ok = std::make_shared<InlineKeyboardButton>();
    ok->text = "t";
    ok->url = "tg://user?id=1";
    EXPECT_NO_THROW(validate_inline_keyboard(one_button(ok)));
    auto bad = std::make_shared<InlineKeyboardButton>();
    bad->text = "t";
    bad->url = "ftp://example.com";
    EXPECT_THROW(validate_inline_keyboard(one_button(bad)), ValidationError);
}

TEST(InlineKeyboard, LoginAndWebAppRequireHttps) {
    auto login = std::make_shared<InlineKeyboardButton>();
    login->text = "login";
    login->login_url = std::make_shared<LoginUrl>();
    login->login_url->url = "http://example.com";
    EXPECT_THROW(validate_inline_keyboard(one_button(login)), ValidationError);

    auto app = std::make_shared<InlineKeyboardButton>();
    app->text = "app";
    app->web_app = std::make_shared<WebAppInfo>();
    app->web_app->url = "https://example.com/app";
    EXPECT_NO_THROW(validate_inline_keyboard(one_button(app)));
}

TEST(InlineKeyboard, CopyTextLengthIsCountedInCodePoints) {
    auto ok = std::make_shared<InlineKeyboardButton>();
    ok->text = "c";
    ok->copy_text = std::make_shared<CopyTextButton>();
    ok->copy_text->text = std::string(256, 'a');
    EXPECT_NO_THROW(validate_inline_keyboard(one_button(ok)));

    auto too_long = std::make_shared<InlineKeyboardButton>();
    too_long->text = "c";
    too_long->copy_text = std::make_shared<CopyTextButton>();
    too_long->copy_text->text = std::string(257, 'a');
    EXPECT_THROW(validate_inline_keyboard(one_button(too_long)), ValidationError);

    // Two-byte characters: 128 of them are 256 code points, 256 bytes long.
    std::string two_byte;
    for (int i = 0; i < 128; ++i) {
        two_byte += "\xC3\xA9";
    }
    EXPECT_EQ(count_code_points(two_byte), 128u);
}

TEST(InlineKeyboard, StyleMustBeOneOfThreeValues) {
    auto b = callback("x", "yes");
    b->style = "primary";
    EXPECT_NO_THROW(validate_inline_keyboard(one_button(b)));
    b->style = "purple";
    EXPECT_THROW(validate_inline_keyboard(one_button(b)), ValidationError);
}

TEST(InlineKeyboard, CallbackGameMustBeFirstOfFirstRow) {
    auto game = std::make_shared<InlineKeyboardButton>();
    game->text = "play";
    game->callback_game = std::make_shared<CallbackGame>();
    InlineKeyboardMarkup first;
    first.inline_keyboard = {{game}};
    EXPECT_NO_THROW(validate_inline_keyboard(first));

    InlineKeyboardMarkup second;
    second.inline_keyboard = {{callback("a", "1"), game}};
    EXPECT_THROW(validate_inline_keyboard(second), ValidationError);
}

TEST(InlineKeyboard, DisabledIsOneOfTheTypeFields) {
    auto alone = std::make_shared<InlineKeyboardButton>();
    alone->text = "off";
    alone->style = "primary";
    alone->disabled = std::make_shared<DisabledButton>();
    EXPECT_NO_THROW(validate_inline_keyboard(one_button(alone)));

    auto two = std::make_shared<InlineKeyboardButton>();
    two->text = "off";
    two->disabled = std::make_shared<DisabledButton>();
    two->url = "https://example.com";
    EXPECT_THROW(validate_inline_keyboard(one_button(two)), ValidationError);
}

TEST(InlineKeyboard, PayFalseIsNotAnAction) {
    auto b = std::make_shared<InlineKeyboardButton>();
    b->text = "x";
    b->pay = false;
    EXPECT_THROW(validate_inline_keyboard(one_button(b)), ValidationError);
    b->pay = true;
    EXPECT_NO_THROW(validate_inline_keyboard(one_button(b)));
}
