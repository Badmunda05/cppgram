// Webhook handling tests for the Bot API 10.5 layer.
#include <gtest/gtest.h>

#include <memory>

#include "cppgram/botapi105/botapi105.h"
#include "fake_transport.h"

using namespace cppgram::botapi105;
using cppgram::testing::FakeTransport;

namespace {

const char* kUpdate = R"({"update_id":3,"message":{"message_id":1,"date":1,"chat":{"id":1,"type":"private"},"text":"hi"}})";

}  // namespace

TEST(Webhook, WrongSecretIsRejected) {
    auto transport = std::make_shared<FakeTransport>();
    Client client(ClientConfig{"123:abc"}, transport);
    Dispatcher dispatcher;
    WebhookHandler handler(client, dispatcher, "secret_1");
    EXPECT_EQ(handler.handle(kUpdate, "wrong").status, 401);
    EXPECT_EQ(handler.handle(kUpdate, "").status, 401);
}

TEST(Webhook, OversizedBodyIsRejected) {
    auto transport = std::make_shared<FakeTransport>();
    Client client(ClientConfig{"123:abc"}, transport);
    Dispatcher dispatcher;
    WebhookHandler handler(client, dispatcher, "secret_1", 10);
    EXPECT_EQ(handler.handle(kUpdate, "secret_1").status, 413);
}

TEST(Webhook, InvalidJsonIsBadRequest) {
    auto transport = std::make_shared<FakeTransport>();
    Client client(ClientConfig{"123:abc"}, transport);
    Dispatcher dispatcher;
    WebhookHandler handler(client, dispatcher, "secret_1");
    EXPECT_EQ(handler.handle("{not json", "secret_1").status, 400);
}

TEST(Webhook, ValidUpdateIsDispatchedAndAcknowledged) {
    auto transport = std::make_shared<FakeTransport>();
    Client client(ClientConfig{"123:abc"}, transport);
    Dispatcher dispatcher;
    std::int64_t seen = 0;
    dispatcher.on_update([&](Client&, const Update& u) { seen = u.update_id; });
    WebhookHandler handler(client, dispatcher, "secret_1");
    const auto response = handler.handle(kUpdate, "secret_1");
    EXPECT_EQ(response.status, 200);
    EXPECT_EQ(seen, 3);
}

TEST(Webhook, SecretMustMatchTelegramRules) {
    EXPECT_TRUE(WebhookHandler::valid_secret("Abc_123-x"));
    EXPECT_FALSE(WebhookHandler::valid_secret(""));
    EXPECT_FALSE(WebhookHandler::valid_secret("has space"));
    EXPECT_FALSE(WebhookHandler::valid_secret(std::string(257, 'a')));
}
