// SPDX-License-Identifier: MIT
// Bot lifecycle of the independent Bot API 10.5 layer: start, stop and thread-safe polling.
#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "cppgram/botapi105/client.h"
#include "cppgram/botapi105/dispatch.h"
#include "cppgram/botapi105/poll.h"
#include "cppgram/botapi105/transport.h"
#include "cppgram/botapi105/webhook.h"

namespace cppgram::botapi105 {

struct BotOptions {
    ClientConfig client{};
    PollingOptions polling{};
    std::function<void(const std::string&)> logger{};   // receives messages that never contain the token
};

class Bot {
public:
    explicit Bot(BotOptions options, std::shared_ptr<HttpTransport> transport = nullptr);
    ~Bot();

    Bot(const Bot&) = delete;
    Bot& operator=(const Bot&) = delete;

    Dispatcher& dispatcher() noexcept { return dispatcher_; }
    Client& client() noexcept { return *client_; }

    // Starts polling on a background thread. Returns at once. Does nothing when already running.
    void start_polling();

    // Polls on the calling thread until stop() is called from another thread or a handler.
    void run_polling();

    // Requests a stop and waits for the background thread. Safe to call more than once, from any thread.
    void stop();

    bool running() const noexcept { return running_.load(); }
    std::string username() const;

    // A webhook handler that shares this bot's client and dispatcher.
    WebhookHandler make_webhook(std::string secret_token);

private:
    void initialize();                  // getMe, stores the username. Caller holds lifecycle_.
    void log(const std::string& message) const;

    BotOptions options_;
    std::unique_ptr<Client> client_;
    Dispatcher dispatcher_;
    mutable std::mutex lifecycle_;
    mutable std::mutex username_mutex_;   // separate: stop() holds lifecycle_ while it joins the polling thread
    std::thread worker_;
    std::atomic<bool> running_{false};
    std::string username_;
};

}  // namespace cppgram::botapi105
