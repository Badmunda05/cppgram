// SPDX-License-Identifier: MIT
// Routing tests: every Update field reaches its handler, and only that handler. NOT COMPILED OR RUN in this phase.
#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>

#include "cppgram/botapi105/botapi105.h"
#include "fake_transport.h"

using namespace cppgram::botapi105;
using cppgram::testing::FakeTransport;

namespace {

Client make_client(std::shared_ptr<FakeTransport> transport) {
    return Client(ClientConfig{"123:abc"}, transport);
}

Update empty_update() {
    Update u;
    u.update_id = 1;
    return u;
}

}  // namespace

TEST(Routing, InlineQueryReachesOnlyItsHandler) {
    auto transport = std::make_shared<FakeTransport>();
    Client client = make_client(transport);
    Dispatcher dispatcher;
    int inline_calls = 0;
    int message_calls = 0;
    dispatcher.on_inline_query([&](Client&, const InlineQuery&) { ++inline_calls; });
    dispatcher.on_message([&](Client&, const Message&) { ++message_calls; });
    Update u = empty_update();
    u.inline_query = std::make_shared<InlineQuery>();
    dispatcher.dispatch(client, u);
    EXPECT_EQ(inline_calls, 1);
    EXPECT_EQ(message_calls, 0);
}

TEST(Routing, ChosenInlineResultAndPollAnswerRoute) {
    auto transport = std::make_shared<FakeTransport>();
    Client client = make_client(transport);
    Dispatcher dispatcher;
    int chosen = 0;
    int answers = 0;
    dispatcher.on_chosen_inline_result([&](Client&, const ChosenInlineResult&) { ++chosen; });
    dispatcher.on_poll_answer([&](Client&, const PollAnswer&) { ++answers; });
    Update a = empty_update();
    a.chosen_inline_result = std::make_shared<ChosenInlineResult>();
    Update b = empty_update();
    b.poll_answer = std::make_shared<PollAnswer>();
    dispatcher.dispatch(client, a);
    dispatcher.dispatch(client, b);
    EXPECT_EQ(chosen, 1);
    EXPECT_EQ(answers, 1);
}

TEST(Routing, BusinessMessageIsNotTreatedAsPlainMessage) {
    auto transport = std::make_shared<FakeTransport>();
    Client client = make_client(transport);
    Dispatcher dispatcher;
    int business = 0;
    int plain = 0;
    dispatcher.on_business_message([&](Client&, const Message&) { ++business; });
    dispatcher.on_message([&](Client&, const Message&) { ++plain; });
    Update u = empty_update();
    u.business_message = std::make_shared<Message>();
    dispatcher.dispatch(client, u);
    EXPECT_EQ(business, 1);
    EXPECT_EQ(plain, 0);
}

TEST(Routing, ShippingAndPreCheckoutRoute) {
    auto transport = std::make_shared<FakeTransport>();
    Client client = make_client(transport);
    Dispatcher dispatcher;
    int shipping = 0;
    int precheckout = 0;
    dispatcher.on_shipping_query([&](Client&, const ShippingQuery&) { ++shipping; });
    dispatcher.on_pre_checkout_query([&](Client&, const PreCheckoutQuery&) { ++precheckout; });
    Update a = empty_update();
    a.shipping_query = std::make_shared<ShippingQuery>();
    Update b = empty_update();
    b.pre_checkout_query = std::make_shared<PreCheckoutQuery>();
    dispatcher.dispatch(client, a);
    dispatcher.dispatch(client, b);
    EXPECT_EQ(shipping, 1);
    EXPECT_EQ(precheckout, 1);
}

TEST(Routing, MembershipAndJoinRequestsRouteSeparately) {
    auto transport = std::make_shared<FakeTransport>();
    Client client = make_client(transport);
    Dispatcher dispatcher;
    int mine = 0;
    int others = 0;
    int join = 0;
    dispatcher.on_my_chat_member([&](Client&, const ChatMemberUpdated&) { ++mine; });
    dispatcher.on_chat_member([&](Client&, const ChatMemberUpdated&) { ++others; });
    dispatcher.on_chat_join_request([&](Client&, const ChatJoinRequest&) { ++join; });
    Update u = empty_update();
    u.my_chat_member = std::make_shared<ChatMemberUpdated>();
    dispatcher.dispatch(client, u);
    Update v = empty_update();
    v.chat_member = std::make_shared<ChatMemberUpdated>();
    dispatcher.dispatch(client, v);
    Update w = empty_update();
    w.chat_join_request = std::make_shared<ChatJoinRequest>();
    dispatcher.dispatch(client, w);
    EXPECT_EQ(mine, 1);
    EXPECT_EQ(others, 1);
    EXPECT_EQ(join, 1);
}

TEST(Routing, UpdateHandlerRunsBeforeKindHandler) {
    auto transport = std::make_shared<FakeTransport>();
    Client client = make_client(transport);
    Dispatcher dispatcher;
    std::string order;
    dispatcher.on_update([&](Client&, const Update&) { order += "u"; });
    dispatcher.on_poll([&](Client&, const Poll&) { order += "p"; });
    Update u = empty_update();
    u.poll = std::make_shared<Poll>();
    dispatcher.dispatch(client, u);
    EXPECT_EQ(order, "up");
}

TEST(Routing, KindHandlerErrorsGoToErrorHandler) {
    auto transport = std::make_shared<FakeTransport>();
    Client client = make_client(transport);
    Dispatcher dispatcher;
    std::string reported;
    dispatcher.on_error([&](const std::exception& e) { reported = e.what(); });
    dispatcher.on_message_reaction([](Client&, const MessageReactionUpdated&) { throw std::runtime_error("boom"); });
    Update u = empty_update();
    u.message_reaction = std::make_shared<MessageReactionUpdated>();
    EXPECT_NO_THROW(dispatcher.dispatch(client, u));
    EXPECT_EQ(reported, "boom");
}
