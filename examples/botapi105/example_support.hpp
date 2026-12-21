// SPDX-License-Identifier: MIT
#pragma once

#include <chrono>
#include <csignal>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>

#include "cppgram/botapi105/botapi105.h"

namespace demo {

namespace api = cppgram::botapi105;

inline volatile std::sig_atomic_t interrupted = 0;

inline void interrupt(int) {
    interrupted = 1;
}

inline std::string require_env(const char* name) {
    const char* value = std::getenv(name);
    if (!value || !*value) {
        throw std::runtime_error(
            std::string("Missing environment variable: ") + name);
    }
    return value;
}

inline api::BotOptions options() {
    api::BotOptions result;
    result.client.token = require_env("BOT_TOKEN");
    return result;
}

inline void send(api::Client& client,
                 const api::Message& message,
                 const std::string& text) {
    if (!message.chat) return;

    api::SendMessageParams request;
    request.chat_id = message.chat->id;
    request.text = text;
    api::sendMessage(client, request);
}

inline void install_error_handler(api::Bot& bot) {
    bot.dispatcher().on_error([](const std::exception&) {
        std::cerr << "Update processing failed\n";
    });
}

inline int poll(api::Bot& bot) {
    install_error_handler(bot);
    std::signal(SIGINT, interrupt);
    std::signal(SIGTERM, interrupt);

    bot.start_polling();

    while (!interrupted && bot.running()) {
        std::this_thread::sleep_for(
            std::chrono::milliseconds(100));
    }

    bot.stop();
    return 0;
}

template<class Task>
int execute(Task task) {
    try {
        return task();
    } catch (const std::exception&) {
        std::cerr << "Example failed; check configuration\n";
        return 1;
    }
}

}
