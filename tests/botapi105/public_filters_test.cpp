// SPDX-License-Identifier: MIT
#include <cppgram/bot.hpp>
#include <gtest/gtest.h>
#include <memory>

namespace bf = cppgram::bot::filters;

TEST(PublicBotFilters, QualifiedComposition) {
    cppgram::bot::Message msg{};
    auto both = bf::command("start") && !bf::is_bot_message();
    auto either = bf::command("start") || bf::command("help");
    auto negated = !bf::command("start");

    msg.text = "/start";
    EXPECT_TRUE(both(msg));
    EXPECT_TRUE(either(msg));
    EXPECT_FALSE(negated(msg));

    msg.text = "/help";
    EXPECT_FALSE(both(msg));
    EXPECT_TRUE(either(msg));
    EXPECT_TRUE(negated(msg));

    msg.text = "/ping";
    EXPECT_FALSE(both(msg));
    EXPECT_FALSE(either(msg));
    EXPECT_TRUE(negated(msg));
}

TEST(PublicBotFilters, ShortCircuit) {
    cppgram::bot::Message msg{};
    int calls = 0;

    bf::MessageFilter yes = [](const auto&) { return true; };
    bf::MessageFilter no = [](const auto&) { return false; };
    bf::MessageFilter counted = [&](const auto&) {
        ++calls;
        return true;
    };

    EXPECT_FALSE((no && counted)(msg));
    EXPECT_EQ(calls, 0);
    EXPECT_TRUE((yes || counted)(msg));
    EXPECT_EQ(calls, 0);
    EXPECT_TRUE((yes && counted)(msg));
    EXPECT_EQ(calls, 1);
}

TEST(PublicBotFilters, DefaultAndCopy) {
    cppgram::bot::Message msg{};
    bf::MessageFilter filter;
    EXPECT_TRUE(filter(msg));

    auto copied = filter;
    EXPECT_TRUE(copied(msg));
}

TEST(PublicBotFilters, SenderClassification) {
    cppgram::bot::Message msg{};
    msg.from_ = std::make_shared<cppgram::botapi105::User>();

    msg.from_->is_bot = true;
    EXPECT_TRUE(bf::is_bot_message()(msg));
    EXPECT_FALSE(bf::is_human_message()(msg));

    msg.from_->is_bot = false;
    EXPECT_FALSE(bf::is_bot_message()(msg));
    EXPECT_TRUE(bf::is_human_message()(msg));

    msg.from_.reset();
    EXPECT_FALSE(bf::is_bot_message()(msg));
    EXPECT_FALSE(bf::is_human_message()(msg));
}
