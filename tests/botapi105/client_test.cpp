// SPDX-License-Identifier: MIT
// Client tests for the Bot API 10.5 layer: envelope handling, error mapping, multipart and cancellation.
#include <gtest/gtest.h>

#include <memory>

#include "cppgram/botapi105/botapi105.h"
#include "fake_transport.h"

using namespace cppgram::botapi105;
using cppgram::testing::FakeTransport;

namespace {

ClientConfig config() {
    ClientConfig c;
    c.token = "123456:ABC_def-1";
    return c;
}

}  // namespace

TEST(Client, ReturnsResultOnSuccess) {
    auto transport = std::make_shared<FakeTransport>();
    transport->responses.push_back({200, R"({"ok":true,"result":{"id":1,"is_bot":true,"first_name":"b","can_join_groups":true,"can_read_all_group_messages":false,"supports_guest_queries":false,"supports_inline_queries":false,"needs_inline_query_location":false,"can_connect_to_business":false,"has_main_web_app":false,"has_topics_enabled":false,"allows_users_to_create_topics":false,"has_topic_sidebar":false,"can_manage_bots":false,"supports_join_request_queries":false}})"});
    Client client(config(), transport);
    const auto me = getMe(client);
    EXPECT_EQ(me->id, 1);
    ASSERT_EQ(transport->requests.size(), 1u);
    EXPECT_NE(transport->requests[0].url.find("/bot123456:ABC_def-1/getMe"), std::string::npos);
}

TEST(Client, ApiErrorCarriesRetryAfter) {
    auto transport = std::make_shared<FakeTransport>();
    transport->responses.push_back({429, R"({"ok":false,"error_code":429,"description":"Too Many Requests",)"
                                         R"("parameters":{"retry_after":7}})"});
    Client client(config(), transport);
    try {
        getMe(client);
        FAIL() << "expected ApiError";
    } catch (const ApiError& error) {
        EXPECT_EQ(error.code(), 429);
        ASSERT_TRUE(error.retry_after().has_value());
        EXPECT_EQ(*error.retry_after(), 7);
    }
}

TEST(Client, NonJsonResponseIsTransportError) {
    auto transport = std::make_shared<FakeTransport>();
    transport->responses.push_back({502, "<html>bad gateway</html>"});
    Client client(config(), transport);
    EXPECT_THROW(getMe(client), TransportError);
}

TEST(Client, ErrorMessagesDoNotContainTheToken) {
    auto transport = std::make_shared<FakeTransport>();
    transport->responses.push_back({500, "not json"});
    Client client(config(), transport);
    try {
        getMe(client);
        FAIL() << "expected TransportError";
    } catch (const TransportError& error) {
        EXPECT_EQ(std::string(error.what()).find("ABC_def"), std::string::npos);
    }
}

TEST(Client, MultipartIsUsedWhenFilesAreAttached) {
    auto transport = std::make_shared<FakeTransport>();
    transport->responses.push_back({200, R"({"ok":true,"result":{"message_id":1,"date":1,"chat":{"id":1,"type":"private"}}})"});
    Client client(config(), transport);
    SendDocumentParams params;
    params.chat_id = std::int64_t{1};
    params.document = InputFile::from_upload(FileUpload{"doc", "a.txt", "text/plain", "hello"});
    sendDocument(client, params);
    ASSERT_EQ(transport->requests.size(), 1u);
    const auto& request = transport->requests[0];
    EXPECT_TRUE(request.multipart);
    bool found_file = false;
    for (const auto& part : request.parts) {
        if (part.name == "doc" && part.is_file && part.data == "hello") {
            found_file = true;
        }
    }
    EXPECT_TRUE(found_file);
}

TEST(Client, RejectsPlainHttpUnlessAllowed) {
    ClientConfig c = config();
    c.api_base = "http://localhost:8081";
    EXPECT_THROW(Client(c, std::make_shared<FakeTransport>()), ConfigError);
    c.allow_plain_http = true;
    EXPECT_NO_THROW(Client(c, std::make_shared<FakeTransport>()));
}

TEST(Client, RejectsMalformedToken) {
    ClientConfig c = config();
    c.token = "bad/token";
    EXPECT_THROW(Client(c, std::make_shared<FakeTransport>()), ConfigError);
}

TEST(Client, CancelledClientMakesNoRequest) {
    auto transport = std::make_shared<FakeTransport>();
    Client client(config(), transport);
    client.request_stop();
    EXPECT_THROW(getMe(client), CancelledError);
    EXPECT_TRUE(transport->requests.empty());
}

TEST(Client, DownloadRejectsPathTraversal) {
    auto transport = std::make_shared<FakeTransport>();
    Client client(config(), transport);
    EXPECT_THROW(client.download("../secret", "out.bin"), ConfigError);
    EXPECT_THROW(client.download("/absolute", "out.bin"), ConfigError);
    EXPECT_NO_THROW(client.download("photos/file_1.jpg", "out.jpg"));
    EXPECT_EQ(transport->downloads.size(), 1u);
}

TEST(Client, OptInFloodRetryReplaysOnlyARejectedRequest) {
    auto t = std::make_shared<FakeTransport>();
    t->responses.push_back({429, R"({"ok":false,"parameters":{"retry_after":1}})"});
    t->responses.push_back({200, R"({"ok":true,"result":true})"});
    auto c = config();
    c.flood_wait = FloodWaitPolicy{};
    Client client(c, t);
    const auto start = std::chrono::steady_clock::now();
    EXPECT_EQ(client.call("sendMessage", {{"text","test"}}, {}), true);
    EXPECT_GE(std::chrono::steady_clock::now() - start, std::chrono::seconds(1));
    ASSERT_EQ(t->requests.size(), 2u);
    EXPECT_EQ(t->requests.front().json_body, t->requests.back().json_body);
}

TEST(Client, FloodBudgetAndAttemptCap) {
    auto c = config();
    c.flood_wait = FloodWaitPolicy{2, std::chrono::seconds(1)};
    for (const int delay : {0, -1, 2}) {
        auto t = std::make_shared<FakeTransport>();
        const auto body = json{{"ok",false},{"parameters",{{"retry_after",delay}}}}.dump();
        t->responses.assign(3, HttpResponse{429,body});
        Client client(c, t);
        EXPECT_THROW(client.call("sendMessage", json::object(), {}), ApiError);
        EXPECT_EQ(t->requests.size(), delay == 0 ? 2u : 1u);
    }
}

TEST(Client, StopDuringFloodAndNoNestedPollingRetries) {
    auto t = std::make_shared<FakeTransport>();
    t->responses.assign(2, HttpResponse{429, R"({"ok":false,"parameters":{"retry_after":30}})"});
    auto c = config();
    c.flood_wait = FloodWaitPolicy{};
    Client client(c, t);
    EXPECT_THROW(client.call("getUpdates", json::object(), {}), ApiError);
    t->after_send = [&] { client.request_stop(); };
    EXPECT_THROW(client.call("sendMessage", json::object(), {}), CancelledError);
    EXPECT_EQ(t->requests.size(), 2u);
}
