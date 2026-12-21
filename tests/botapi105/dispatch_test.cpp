// SPDX-License-Identifier: MIT
// Command parsing and dispatch tests for the Bot API 10.5 layer.
#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>

#include "cppgram/botapi105/botapi105.h"
#include "fake_transport.h"

using namespace cppgram::botapi105;
using cppgram::testing::FakeTransport;

namespace {

std::vector<std::shared_ptr<MessageEntity>> command_entity(std::int64_t offset, std::int64_t length) {
    auto e = std::make_shared<MessageEntity>();
    e->type = "bot_command";
    e->offset = offset;
    e->length = length;
    return {e};
}

Update text_update(const std::string& text, std::int64_t command_length) {
    Update u;
    u.update_id = 1;
    u.message = std::make_shared<Message>();
    u.message->message_id = 1;
    u.message->date = 1;
    u.message->chat = std::make_shared<Chat>();
    u.message->chat->id = 5;
    u.message->chat->type = "private";
    u.message->text = text;
    u.message->entities = command_entity(0, command_length);
    return u;
}

}  // namespace

TEST(ParseCommand, ReadsNameAndArguments) {
    const auto c = parse_command("/start hello world", command_entity(0, 6), "");
    ASSERT_TRUE(c.has_value());
    EXPECT_EQ(c->command, "start");
    EXPECT_EQ(c->arguments, "hello world");
}

TEST(ParseCommand, AcceptsOwnUsernameAndRejectsOtherBots) {
    EXPECT_TRUE(parse_command("/ping@mybot", command_entity(0, 11), "MyBot").has_value());
    EXPECT_FALSE(parse_command("/ping@otherbot", command_entity(0, 14), "MyBot").has_value());
    EXPECT_FALSE(parse_command("/ping@mybot", command_entity(0, 11), "").has_value());
}

TEST(ParseCommand, ArgumentsKeepMultibyteTextIntact) {
    const std::string text = "/ping \xF0\x9F\x98\x80 x";  // a 4-byte emoji after the command
    const auto c = parse_command(text, command_entity(0, 5), "");
    ASSERT_TRUE(c.has_value());
    EXPECT_EQ(c->arguments, "\xF0\x9F\x98\x80 x");
}

TEST(ParseCommand, NoEntityNoCommand) {
    EXPECT_FALSE(parse_command("/ping", {}, "").has_value());
    EXPECT_FALSE(parse_command("ping", command_entity(0, 4), "").has_value());
}

TEST(Dispatcher, RoutesCommandCaseInsensitively) {
    auto transport = std::make_shared<FakeTransport>();
    Client client(ClientConfig{"123:abc"}, transport);
    Dispatcher dispatcher;
    int calls = 0;
    std::string seen;
    dispatcher.on_command("PING", [&](Client&, const Message&, const CommandInvocation& inv) {
        ++calls;
        seen = inv.command;
    });
    dispatcher.dispatch(client, text_update("/ping", 5));
    EXPECT_EQ(calls, 1);
    EXPECT_EQ(seen, "ping");
}

TEST(Dispatcher, FallsBackToMessageHandlerWhenNoCommandMatches) {
    auto transport = std::make_shared<FakeTransport>();
    Client client(ClientConfig{"123:abc"}, transport);
    Dispatcher dispatcher;
    int messages = 0;
    dispatcher.on_message([&](Client&, const Message&) { ++messages; });
    dispatcher.dispatch(client, text_update("/unknown", 8));
    EXPECT_EQ(messages, 1);
}

TEST(Dispatcher, HandlerErrorsGoToErrorHandlerAndDoNotEscape) {
    auto transport = std::make_shared<FakeTransport>();
    Client client(ClientConfig{"123:abc"}, transport);
    Dispatcher dispatcher;
    std::string reported;
    dispatcher.on_error([&](const std::exception& e) { reported = e.what(); });
    dispatcher.on_update([](Client&, const Update&) { throw std::runtime_error("boom"); });
    EXPECT_NO_THROW(dispatcher.dispatch(client, text_update("hello", 0)));
    EXPECT_EQ(reported, "boom");
}
