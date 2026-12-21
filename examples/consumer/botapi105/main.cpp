// Command bot: /start, /ping and /alive. The token is read from the BOT_TOKEN environment variable and is never stored.
// Run: BOT_TOKEN=... ./consumer_botapi105   (stop with Ctrl+C)
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>

#include "cppgram/botapi105/botapi105.h"

namespace {

std::atomic<bool> g_interrupted{false};

void on_signal(int) {
    g_interrupted.store(true);
}

void reply(cppgram::botapi105::Client& client, const cppgram::botapi105::Message& message, const std::string& text) {
    cppgram::botapi105::SendMessageParams params;
    params.chat_id = message.chat->id;
    params.text = text;
    cppgram::botapi105::sendMessage(client, params);
}

}  // namespace

int main() {
    using namespace cppgram::botapi105;

    const char* token = std::getenv("BOT_TOKEN");
    if (token == nullptr || *token == '\0') {
        std::fprintf(stderr, "set BOT_TOKEN in the environment\n");
        return 1;
    }

    BotOptions options;
    options.client.token = token;
    options.logger = [](const std::string& message) { std::fprintf(stderr, "[bot] %s\n", message.c_str()); };
    Bot bot(options);
    const auto started = std::chrono::steady_clock::now();

    bot.dispatcher().on_command("start", [](Client& client, const Message& message, const CommandInvocation&) {
        reply(client, message, "hello, send /ping or /alive");
    });
    bot.dispatcher().on_command("ping", [](Client& client, const Message& message, const CommandInvocation&) {
        reply(client, message, "pong");
    });
    bot.dispatcher().on_command("alive", [started](Client& client, const Message& message, const CommandInvocation&) {
        const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - started).count();
        reply(client, message, "alive for " + std::to_string(seconds) + "s");
    });
    bot.dispatcher().on_error([](const std::exception& error) {
        std::fprintf(stderr, "[handler] %s\n", error.what());
    });

    std::signal(SIGINT, on_signal);
    bot.start_polling();
    while (!g_interrupted.load() && bot.running()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
    bot.stop();
    return 0;
}
