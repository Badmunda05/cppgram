// SPDX-License-Identifier: MIT
#include <cppgram/bot.hpp>
#include <cppgram/client.hpp>
#include <gtest/gtest.h>
#include <type_traits>

TEST(PublicCombinedApi, IndependentFilters) {
    namespace bf = cppgram::bot::filters;
    namespace mf = cppgram::mtproto::filters;

    cppgram::bot::Message bot_msg{};
    cppgram::Message mt_msg{};

    auto bot_filter = bf::command("start");
    auto mt_filter = mf::command("start") && mf::text();

    bot_msg.text = "/start";
    mt_msg.text = "/start";

    EXPECT_TRUE(bot_filter(bot_msg));
    EXPECT_TRUE(mt_filter(mt_msg));

    bot_msg.text = "/ping";
    mt_msg.text = "/ping";

    EXPECT_FALSE(bot_filter(bot_msg));
    EXPECT_FALSE(mt_filter(mt_msg));
}

TEST(PublicCombinedApi, SessionAlias) {
    static_assert(std::is_same_v<
        cppgram::mtproto::SessionString, std::string>);
    SUCCEED();
}

TEST(PublicCombinedApi, LegacyFilterCompatibility) {
    static_assert(std::is_same_v<
        cppgram::filters::MessageFilter,
        cppgram::mtproto::filters::MessageFilter>);
    SUCCEED();
}
