// SPDX-License-Identifier: MIT
// Bot API 10.5 webhook listener. Select POSIX cpp-httplib or Boost.Beast in CMake.
// This header has no Boost types. It is part of the optional component cppgram_botapi105_webhook.
//
// The listener speaks plain HTTP. Telegram requires an HTTPS webhook URL, so run the listener behind a reverse proxy
// that terminates TLS. docs/independence/WEBHOOK_DEPLOYMENT.md describes the required setup.
#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#include "cppgram/botapi105/client.h"
#include "cppgram/botapi105/dispatch.h"

namespace cppgram::botapi105 {

struct WebhookServerOptions {
    std::string bind_address = "127.0.0.1";          // keep on loopback when a reverse proxy is in front
    std::uint16_t port = 8080;                       // 0 picks a free port; WebhookServer::port() reports it
    std::string path = "/webhook";                   // must start with '/'; the query string is ignored
    std::string secret_token;                        // required; sent by Telegram in X-Telegram-Bot-Api-Secret-Token
    std::size_t max_body_bytes = std::size_t{1} << 20;          // larger bodies get 413
    std::chrono::seconds read_timeout{10};           // whole request must arrive within this time
    std::chrono::seconds write_timeout{10};          // response must be written within this time
    std::size_t max_concurrent_connections = 64;     // further connections are closed at once
    std::size_t worker_threads = 2;                  // threads that run the listener and the handlers
    std::chrono::seconds shutdown_grace{10};         // stop() waits this long for requests in progress
    std::function<void(const std::string&)> logger;  // never receives the secret token or the request body
};

class WebhookServer {
public:
    // Throws ConfigError for invalid options (secret token rules, path, worker count, timeouts).
    // The client and dispatcher must outlive the server.
    WebhookServer(Client& client, Dispatcher& dispatcher, WebhookServerOptions options);
    ~WebhookServer();

    WebhookServer(const WebhookServer&) = delete;
    WebhookServer& operator=(const WebhookServer&) = delete;

    // Binds and starts the worker threads. Returns at once. Throws TransportError when the address cannot be bound.
    // Does nothing when already running.
    void start();

    // Stops accepting, waits up to shutdown_grace for requests in progress, then closes what is left and joins the
    // threads. Safe to call more than once. Call it from a thread that is not one of the listener's workers.
    void stop();

    bool running() const noexcept;

    // The bound port. Meaningful after start().
    std::uint16_t port() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace cppgram::botapi105
