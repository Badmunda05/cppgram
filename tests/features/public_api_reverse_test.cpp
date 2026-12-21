// SPDX-License-Identifier: MIT
#include <cppgram/client.hpp>
#include <cppgram/bot.hpp>
#include <gtest/gtest.h>
#include <type_traits>

TEST(PublicCombinedApi, ReverseHeaderOrder) {
    static_assert(std::is_same_v<
        cppgram::mtproto::Client, cppgram::Client>);

    static_assert(std::is_same_v<
        cppgram::bot::Bot, cppgram::Bot>);

    cppgram::bot::Message bot_msg{};
    cppgram::Message mt_msg{};

    bot_msg.text = "/start";
    mt_msg.text = "/start";

    EXPECT_TRUE(cppgram::bot::filters::command("start")(bot_msg));
    EXPECT_TRUE(cppgram::mtproto::filters::command("start")(mt_msg));
}
