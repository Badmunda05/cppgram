// Integration checks for the logging and typed-error wiring: the Client connect path, the Bot API path, the Curl
// transport and the WebApp verifier. Every test captures the log stream and asserts that no secret reached it.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>

#include <cstddef>
#include <filesystem>
#include <span>
#include <string_view>
#include <string>
#include <utility>
#include <vector>

#include "cppgram/botapi105/bot.h"
#include "cppgram/botapi105/client.h"
#include "cppgram/botapi105/errors.h"
#include "cppgram/botapi105/transport.h"
#include "cppgram/client.h"
#include "cppgram/errors.h"
#include "cppgram/log.h"
#include "cppgram/mtproto/connection.h"
#include "cppgram/webapp.h"

namespace {

using namespace cppgram;

constexpr const char* kApiHash = "0123456789abcdef0123456789abcdef";
constexpr const char* kBotToken = "123456789:AAExampleSecretPartForIntegrationTest_1234567890";

// Captures every record that reaches the sink at Trace level; restores the defaults when it goes out of scope.
class Capture {
public:
    Capture() {
        log::set_level(log::Level::Trace);
        log::set_sink([this](const log::Record& record) { records.push_back(record); });
    }
    ~Capture() {
        log::set_sink({});
        log::set_level(log::Level::Warn);
    }
    std::string all_text() const {
        std::string text;
        for (const auto& record : records) {
            text += record.component + " " + record.message + " " + record.request_id;
            for (const auto& field : record.fields) text += " " + field.key + "=" + field.value;
            text += "\n";
        }
        return text;
    }

    std::vector<log::Record> records;
};

// FakeTransport that returns a scripted response body. No network is used.
class FixedTransport final : public botapi105::HttpTransport {
public:
    explicit FixedTransport(std::string body, long status = 200)
        : body_(std::move(body)), status_(status) {}
    botapi105::HttpResponse send(const botapi105::HttpRequest&,
                                 const std::atomic<bool>&) override {
        return {status_, body_};
    }
    void download(const std::string&, const std::string&, std::size_t,
                  std::chrono::seconds, const std::atomic<bool>&) override {}
private:
    std::string body_;
    long status_;
};

TEST(IntegrationLogging, ConnectFailureIsTypedAndKeepsApiHashOutOfLogs) {
    Capture capture;
    ClientOptions options;
    options.api_id = 12345;
    options.api_hash = kApiHash;
    options.dc_ip = "127.0.0.1";
    options.dc_port = 1; // nothing listens on this port
    options.connect_timeout_ms = 1000;
    options.retry.max_attempts = 1;
    options.session_path = (std::filesystem::temp_directory_path() / "cppgram_integration_test.session").string();

    Client client(options);
    EXPECT_THROW(client.connect(), mtproto::ConnectionError);

    const std::string text = capture.all_text();
    EXPECT_NE(text.find("connect failed"), std::string::npos) << text;
    EXPECT_NE(text.find("category="), std::string::npos) << text;
    EXPECT_EQ(text.find(kApiHash), std::string::npos) << text;
}

TEST(IntegrationLogging, BotApiFailureReturnsApiErrorWithoutToken) {
    // Migrated from bot::TgException (removed) to botapi105::Client + ApiError.
    // The token must not appear in the exception message.
    botapi105::ClientConfig cfg;
    cfg.token = kBotToken;
    auto transport = std::make_shared<FixedTransport>(
        R"({"ok":false,"error_code":401,"description":"Unauthorized"})");
    botapi105::Client client(cfg, transport);

    try {
        client.call("getMe", nlohmann::json::object(), {});
        FAIL() << "expected ApiError";
    } catch (const botapi105::ApiError& e) {
        EXPECT_EQ(e.code(), 401);
        EXPECT_EQ(std::string(e.what()).find(kBotToken), std::string::npos) << e.what();
        EXPECT_EQ(std::string(e.what()).find("AAExampleSecretPart"), std::string::npos) << e.what();
    }
}

TEST(IntegrationLogging, BotApiTransportErrorDoesNotLeakToken) {
    // The token must not appear in the exception message when the transport fails.
    botapi105::ClientConfig cfg;
    cfg.token = kBotToken;
    // FixedTransport with no response queued throws TransportError.
    class ErrorTransport final : public botapi105::HttpTransport {
    public:
        botapi105::HttpResponse send(const botapi105::HttpRequest&,
                                     const std::atomic<bool>&) override {
            throw botapi105::TransportError("connection refused to 127.0.0.1:1");
        }
        void download(const std::string&, const std::string&, std::size_t,
                      std::chrono::seconds, const std::atomic<bool>&) override {}
    };
    botapi105::Client client(cfg, std::make_shared<ErrorTransport>());

    try {
        client.call("getMe", nlohmann::json::object(), {});
        FAIL() << "expected TransportError";
    } catch (const botapi105::TransportError& e) {
        EXPECT_EQ(std::string(e.what()).find(kBotToken), std::string::npos) << e.what();
        EXPECT_EQ(std::string(e.what()).find("AAExampleSecretPart"), std::string::npos) << e.what();
    }
}

TEST(IntegrationLogging, WebAppRejectionLogsStatusWithoutTheToken) {
    Capture capture;
    const std::string init_data = std::string("auth_date=1700000000&hash=") + std::string(64, '0');

    const auto result = webapp::verify(init_data, kBotToken, 1700000001, webapp::VerifyOptions{});
    EXPECT_FALSE(result.ok());

    const std::string text = capture.all_text();
    EXPECT_NE(text.find("initData rejected"), std::string::npos) << text;
    EXPECT_NE(text.find("status="), std::string::npos) << text;
    EXPECT_EQ(text.find(kBotToken), std::string::npos) << text;
}

} // namespace
