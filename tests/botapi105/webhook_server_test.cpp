// SPDX-License-Identifier: MIT
// Webhook listener configuration tests. Only the constructor is exercised: no socket is opened.
// NOT COMPILED OR RUN in this phase. Built only with CPPGRAM_BUILD_BOTAPI105_WEBHOOK=ON.
#include <gtest/gtest.h>

#include <memory>

#include "cppgram/botapi105/botapi105.h"
#include "cppgram/botapi105/webhook_server.h"
#include "fake_transport.h"

using namespace cppgram::botapi105;
using cppgram::testing::FakeTransport;

namespace {

WebhookServerOptions valid_options() {
    WebhookServerOptions o;
    o.secret_token = "secret_1";
    o.port = 0;
    return o;
}

}  // namespace

TEST(WebhookServer, RejectsMissingSecretToken) {
    auto transport = std::make_shared<FakeTransport>();
    Client client(ClientConfig{"123:abc"}, transport);
    Dispatcher dispatcher;
    WebhookServerOptions o = valid_options();
    o.secret_token.clear();
    EXPECT_THROW(WebhookServer(client, dispatcher, o), ConfigError);
}

TEST(WebhookServer, RejectsPathWithoutLeadingSlash) {
    auto transport = std::make_shared<FakeTransport>();
    Client client(ClientConfig{"123:abc"}, transport);
    Dispatcher dispatcher;
    WebhookServerOptions o = valid_options();
    o.path = "webhook";
    EXPECT_THROW(WebhookServer(client, dispatcher, o), ConfigError);
}

TEST(WebhookServer, RejectsZeroWorkersAndZeroConnections) {
    auto transport = std::make_shared<FakeTransport>();
    Client client(ClientConfig{"123:abc"}, transport);
    Dispatcher dispatcher;
    WebhookServerOptions a = valid_options();
    a.worker_threads = 0;
    EXPECT_THROW(WebhookServer(client, dispatcher, a), ConfigError);
    WebhookServerOptions b = valid_options();
    b.max_concurrent_connections = 0;
    EXPECT_THROW(WebhookServer(client, dispatcher, b), ConfigError);
}

TEST(WebhookServer, RejectsNonIpBindAddressAtStart) {
    auto transport = std::make_shared<FakeTransport>();
    Client client(ClientConfig{"123:abc"}, transport);
    Dispatcher dispatcher;
    WebhookServerOptions o = valid_options();
    o.bind_address = "not an address";
    WebhookServer server(client, dispatcher, o);
    EXPECT_THROW(server.start(), ConfigError);
}
