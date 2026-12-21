// SPDX-License-Identifier: MIT
// Local HTTP integration tests for CppGram webhook contracts.

#include <gtest/gtest.h>
#include <boost/asio.hpp>
#include <boost/beast.hpp>
#include <atomic>
#include <chrono>
#include <future>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>

#include "cppgram/botapi105/botapi105.h"
#include "cppgram/botapi105/webhook_server.h"
#include "fake_transport.h"

namespace {

namespace api = cppgram::botapi105;
namespace net = boost::asio;
namespace beast = boost::beast;
namespace http = beast::http;

using net::ip::tcp;
using namespace std::chrono_literals;

struct Reply {
    int status = -1;
    std::string allow;
};

class WebhookContract : public testing::Test {
protected:
    std::shared_ptr<cppgram::testing::FakeTransport> transport =
        std::make_shared<cppgram::testing::FakeTransport>();

    api::Client client{api::ClientConfig{"987:contract"}, transport};
    api::Dispatcher dispatcher;
    api::WebhookServerOptions settings;

    std::atomic<unsigned> received{0};
    std::atomic<unsigned> failures{0};

    std::unique_ptr<api::WebhookServer> listener;

    const std::string secret = "contract_secret_42";

    void SetUp() override {
        settings.bind_address = "127.0.0.1";
        settings.port = 0;
        settings.secret_token = secret;
        settings.read_timeout = 2s;
        settings.write_timeout = 2s;
        settings.shutdown_grace = 2s;

        dispatcher.on_message(
            [this](api::Client&, const api::Message&) {
                received.fetch_add(1);
            });

        dispatcher.on_error(
            [this](const std::exception&) {
                failures.fetch_add(1);
            });
    }

    void launch() {
        listener = std::make_unique<api::WebhookServer>(
            client, dispatcher, settings);
        listener->start();
    }

    void TearDown() override {
        if (listener) {
            listener->stop();
        }
    }

    std::string payload(int id = 42) const {
        api::json document = {
            {"update_id", id},
            {"message", {
                {"message_id", id},
                {"date", 1},
                {"chat", {
                    {"id", 88},
                    {"type", "private"}
                }},
                {"text", "contract event"}
            }}
        };

        return document.dump();
    }

    Reply exchange(
        http::verb method,
        const std::string& path,
        const std::string& body,
        const std::string& credential) {

        net::io_context io;
        beast::tcp_stream stream(io);

        boost::system::error_code ec;

        stream.connect(
            tcp::endpoint(
                net::ip::make_address("127.0.0.1"),
                listener->port()),
            ec);

        if (ec) {
            return {};
        }

        http::request<http::string_body> request{
            method, path, 11};

        request.set(http::field::host, "localhost");
        request.set(http::field::content_type, "application/json");
        request.keep_alive(false);

        if (!credential.empty()) {
            request.set(
                "X-Telegram-Bot-Api-Secret-Token",
                credential);
        }

        request.body() = body;
        request.prepare_payload();

        beast::flat_buffer buffer;
        http::response<http::string_body> response;

        Reply result;

        stream.expires_after(5s);

        http::async_write(
            stream, request,
            [&](boost::system::error_code error, std::size_t) {
                if (error) {
                    return;
                }

                stream.expires_after(5s);

                http::async_read(
                    stream, buffer, response,
                    [&](boost::system::error_code read_error,
                        std::size_t) {
                        if (!read_error) {
                            result.status =
                                static_cast<int>(
                                    response.result_int());

                            auto field =
                                response.find(http::field::allow);

                            if (field != response.end()) {
                                result.allow =
                                    std::string(field->value());
                            }
                        }
                    });
            });

        io.run();

        return result;
    }

    Reply submit(int id = 42) {
        return exchange(
            http::verb::post,
            settings.path,
            payload(id),
            secret);
    }

    void connect_idle(tcp::socket& socket) {
        socket.connect(tcp::endpoint(
            net::ip::make_address("127.0.0.1"),
            listener->port()));
    }

    void send_partial(tcp::socket& socket) {
        const std::string prefix =
            "POST /webhook HTTP/1.1\r\n"
            "Host: localhost\r\n";

        net::write(socket, net::buffer(prefix));
    }
};

TEST_F(WebhookContract, ListenerLifecycleIsRepeatable) {
    launch();

    ASSERT_TRUE(listener->running());
    ASSERT_GT(listener->port(), 0);

    const auto bound = listener->port();

    listener->start();

    EXPECT_EQ(listener->port(), bound);

    listener->stop();
    listener->stop();

    EXPECT_FALSE(listener->running());
}

TEST_F(WebhookContract, AuthenticatedEventIsAccepted) {
    launch();

    EXPECT_EQ(submit().status, 200);
    EXPECT_EQ(received.load(), 1u);
}

TEST_F(WebhookContract, IncorrectCredentialIsRejected) {
    launch();

    const auto result = exchange(
        http::verb::post,
        settings.path,
        payload(),
        "invalid_credential");

    EXPECT_EQ(result.status, 401);
    EXPECT_EQ(received.load(), 0u);
}

TEST_F(WebhookContract, CredentialHeaderIsMandatory) {
    launch();

    EXPECT_EQ(exchange(
        http::verb::post,
        settings.path,
        payload(),
        "").status, 401);

    EXPECT_EQ(received.load(), 0u);
}

TEST_F(WebhookContract, UnregisteredEndpointIsRejected) {
    launch();

    EXPECT_EQ(exchange(
        http::verb::post,
        "/not-registered",
        payload(),
        secret).status, 404);

    EXPECT_EQ(received.load(), 0u);
}

TEST_F(WebhookContract, EndpointRequiresPostMethod) {
    launch();

    const auto result = exchange(
        http::verb::get,
        settings.path,
        "",
        secret);

    EXPECT_EQ(result.status, 405);
    EXPECT_EQ(result.allow, "POST");
    EXPECT_EQ(received.load(), 0u);
}

TEST_F(WebhookContract, RequestBodyLimitIsEnforced) {
    settings.max_body_bytes = 32;

    launch();

    ASSERT_GT(payload().size(), settings.max_body_bytes);

    EXPECT_EQ(submit().status, 413);
    EXPECT_EQ(received.load(), 0u);
}

TEST_F(WebhookContract, InvalidDocumentCannotReachDispatcher) {
    launch();

    EXPECT_EQ(exchange(
        http::verb::post,
        settings.path,
        "[invalid",
        secret).status, 400);

    EXPECT_EQ(received.load(), 0u);
}

TEST_F(WebhookContract, IdleConnectionExpires) {
    settings.read_timeout = 1s;

    launch();

    net::io_context io;
    tcp::socket socket(io);

    connect_idle(socket);

    net::steady_timer deadline(io, 5s);

    bool closed = false;
    bool expired = false;

    char byte{};

    socket.async_read_some(
        net::buffer(&byte, 1),
        [&](boost::system::error_code error, std::size_t) {
            closed = error == net::error::eof ||
                     error == net::error::connection_reset;
            deadline.cancel();
        });

    deadline.async_wait(
        [&](boost::system::error_code error) {
            if (!error) {
                expired = true;
                socket.cancel();
            }
        });

    io.run();

    EXPECT_TRUE(closed);
    EXPECT_FALSE(expired);
    EXPECT_EQ(received.load(), 0u);
}

TEST_F(WebhookContract, CapacityLimitRejectsAdditionalPeer) {
    settings.max_concurrent_connections = 1;
    settings.read_timeout = 4s;

    launch();

    net::io_context io;
    tcp::socket occupied(io);

    connect_idle(occupied);
    send_partial(occupied);

    std::this_thread::sleep_for(250ms);

    EXPECT_EQ(submit().status, -1);
    EXPECT_EQ(received.load(), 0u);

    occupied.close();
}

TEST_F(WebhookContract, IncompletePeerDoesNotBlockOtherRequests) {
    settings.read_timeout = 4s;

    launch();

    net::io_context io;
    tcp::socket occupied(io);

    connect_idle(occupied);
    send_partial(occupied);

    EXPECT_EQ(submit(100).status, 200);
    EXPECT_EQ(received.load(), 1u);

    occupied.close();
}

TEST_F(WebhookContract, ListenerAcceptsSuccessiveEvents) {
    launch();

    for (int id : {100, 101, 102}) {
        EXPECT_EQ(submit(id).status, 200);
    }

    EXPECT_EQ(received.load(), 3u);
}

TEST_F(WebhookContract, ParallelRequestsRemainIndependent) {
    launch();

    auto first = std::async(
        std::launch::async,
        [&] { return submit(201); });

    auto second = std::async(
        std::launch::async,
        [&] { return submit(202); });

    EXPECT_EQ(first.get().status, 200);
    EXPECT_EQ(second.get().status, 200);

    EXPECT_EQ(received.load(), 2u);
}

TEST_F(WebhookContract, HandlerExceptionDoesNotChangeAcknowledgment) {
    dispatcher.on_message(
        [](api::Client&, const api::Message&) {
            throw std::runtime_error("contract handler failure");
        });

    launch();

    EXPECT_EQ(submit().status, 200);
    EXPECT_EQ(received.load(), 1u);
    EXPECT_EQ(failures.load(), 1u);
}

TEST_F(WebhookContract, ShutdownCompletesWithIdlePeer) {
    settings.shutdown_grace = 1s;
    settings.read_timeout = 10s;

    launch();

    net::io_context io;
    tcp::socket occupied(io);

    connect_idle(occupied);
    send_partial(occupied);

    std::this_thread::sleep_for(100ms);

    const auto start = std::chrono::steady_clock::now();

    listener->stop();

    EXPECT_LT(
        std::chrono::steady_clock::now() - start,
        5s);

    EXPECT_FALSE(listener->running());

    occupied.close();
}

} // namespace
