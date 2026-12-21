// SPDX-License-Identifier: MIT
#include "cppgram/botapi105/bot.h"

#include <exception>
#include <utility>

#include "cppgram/botapi105/errors.h"
#include "cppgram/botapi105/generated/methods.h"

namespace cppgram::botapi105 {

Bot::Bot(BotOptions options, std::shared_ptr<HttpTransport> transport) : options_(std::move(options)) {
    client_ = std::make_unique<Client>(options_.client, std::move(transport));
}

Bot::~Bot() {
    stop();
}

void Bot::log(const std::string& message) const {
    if (options_.logger) {
        options_.logger(message);
    }
}

void Bot::initialize() {
    const auto me = getMe(*client_);
    if (me && me->username) {
        {
            std::lock_guard<std::mutex> name_lock(username_mutex_);
            username_ = *me->username;
        }
        dispatcher_.set_bot_username(*me->username);
    }
}

void Bot::start_polling() {
    std::lock_guard<std::mutex> lock(lifecycle_);
    if (running_.load()) {
        return;
    }
    if (worker_.joinable()) {
        worker_.join();  // a previous run has finished
    }
    client_->reset_stop();  // before initialize(): a stop requested earlier must not make getMe fail
    initialize();
    auto poller = std::make_shared<Poller>(*client_, options_.polling);
    running_.store(true);
    worker_ = std::thread([this, poller] {
        try {
            poller->run([this](const Update& update) { dispatcher_.dispatch(*client_, update); },
                        [this](const std::string& message) { log(message); });
        } catch (const std::exception& error) {
            log(std::string("polling stopped: ") + error.what());
        }
        running_.store(false);
    });
}

void Bot::run_polling() {
    std::shared_ptr<Poller> poller;
    {
        std::lock_guard<std::mutex> lock(lifecycle_);
        if (running_.load()) {
            throw Error("polling is already running");
        }
        client_->reset_stop();
        initialize();
        poller = std::make_shared<Poller>(*client_, options_.polling);
        running_.store(true);
    }
    try {
        poller->run([this](const Update& update) { dispatcher_.dispatch(*client_, update); },
                    [this](const std::string& message) { log(message); });
    } catch (...) {
        running_.store(false);
        throw;
    }
    running_.store(false);
}

void Bot::stop() {
    std::lock_guard<std::mutex> lock(lifecycle_);
    client_->request_stop();
    if (worker_.joinable() && worker_.get_id() != std::this_thread::get_id()) {
        worker_.join();
    }
}

std::string Bot::username() const {
    std::lock_guard<std::mutex> lock(username_mutex_);
    return username_;
}

WebhookHandler Bot::make_webhook(std::string secret_token) {
    return WebhookHandler(*client_, dispatcher_, std::move(secret_token));
}

}  // namespace cppgram::botapi105
