// Long polling tests for the Bot API 10.5 layer: offset progression, stop and backoff logging.
#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

#include "cppgram/botapi105/botapi105.h"
#include "fake_transport.h"

using namespace cppgram::botapi105;
using cppgram::testing::FakeTransport;

TEST(Poll, AdvancesOffsetAfterEachUpdate) {
    auto transport = std::make_shared<FakeTransport>();
    transport->responses.push_back({200, R"({"ok":true,"result":[{"update_id":10},{"update_id":11}]})"});
    transport->responses.push_back({200, R"({"ok":true,"result":[]})"});
    Client client(ClientConfig{"123:abc"}, transport);
    Poller poller(client, PollingOptions{});
    std::vector<std::int64_t> seen;
    transport->after_send = [&] {
        if (transport->requests.size() == 2) {
            client.request_stop();
        }
    };
    poller.run([&](const Update& u) { seen.push_back(u.update_id); }, [](const std::string&) {});
    EXPECT_EQ(seen, (std::vector<std::int64_t>{10, 11}));
    EXPECT_EQ(poller.next_offset(), 12);
    ASSERT_EQ(transport->requests.size(), 2u);
    EXPECT_NE(transport->requests[1].json_body.find("\"offset\":12"), std::string::npos);
}

TEST(Poll, ApiErrorIsLoggedAndPollingContinues) {
    auto transport = std::make_shared<FakeTransport>();
    transport->responses.push_back({429, R"({"ok":false,"error_code":429,"description":"slow down",)"
                                         R"("parameters":{"retry_after":0}})"});
    transport->responses.push_back({200, R"({"ok":true,"result":[]})"});
    Client client(ClientConfig{"123:abc"}, transport);
    PollingOptions options;
    options.min_backoff = std::chrono::milliseconds(1);
    Poller poller(client, options);
    std::vector<std::string> logs;
    transport->after_send = [&] {
        if (transport->requests.size() == 2) {
            client.request_stop();
        }
    };
    poller.run([](const Update&) {}, [&](const std::string& m) { logs.push_back(m); });
    ASSERT_FALSE(logs.empty());
    EXPECT_NE(logs[0].find("429"), std::string::npos);
    EXPECT_EQ(transport->requests.size(), 2u);
}

TEST(Poll, RejectsOutOfRangeTimeout) {
    auto transport = std::make_shared<FakeTransport>();
    Client client(ClientConfig{"123:abc"}, transport);
    PollingOptions options;
    options.poll_timeout = std::chrono::seconds(51);
    EXPECT_THROW(Poller(client, options), ConfigError);
}
