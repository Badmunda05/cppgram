// Webhook bot: /start sends a validated inline keyboard, /ping answers, and every other text is echoed.
// Environment: BOT_TOKEN (never stored), WEBHOOK_SECRET (1 to 256 characters from A-Za-z0-9_-),
// WEBHOOK_PORT (default 8080, keep on loopback behind a TLS reverse proxy).
// Stop with Ctrl+C. The listener drains in-flight requests before exiting.
#include <atomic>
#include <csignal>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <thread>

#include "cppgram/botapi105/botapi105.h"
#include "cppgram/botapi105/webhook_server.h"

namespace {

std::atomic<bool> g_interrupted{false};

void on_signal(int) {
    g_interrupted.store(true);
}

std::string env_or(const char* name, const std::string& fallback) {
    const char* value = std::getenv(name);
    return (value != nullptr && *value != '\0') ? std::string(value) : fallback;
}

void reply(cppgram::botapi105::Client& client, const cppgram::botapi105::Message& message, const std::string& text) {
    cppgram::botapi105::SendMessageParams params;
    params.chat_id = message.chat->id;
    params.text = text;
    cppgram::botapi105::sendMessage(client, params);
}

// Builds the /start keyboard and checks it against the Bot API rules before sending it.
void reply_with_keyboard(cppgram::botapi105::Client& client, const cppgram::botapi105::Message& message) {
    using namespace cppgram::botapi105;
    auto ping = std::make_shared<InlineKeyboardButton>();
    ping->text = "Ping";
    ping->callback_data = "ping";
    auto docs = std::make_shared<InlineKeyboardButton>();
    docs->text = "Docs";
    docs->url = "https://core.telegram.org/bots/api";
    InlineKeyboardMarkup markup;
    markup.inline_keyboard = {{ping, docs}};
    validate_inline_keyboard(markup);  // throws ValidationError: the request is never sent when a rule fails

    SendMessageParams params;
    params.chat_id = message.chat->id;
    params.text = "choose an action";
    params.reply_markup = std::make_shared<InlineKeyboardMarkup>(markup);
    sendMessage(client, params);
}

}  // namespace

int main() {
    using namespace cppgram::botapi105;

    const char* token = std::getenv("BOT_TOKEN");
    if (token == nullptr || *token == '\0') {
        std::fprintf(stderr, "set BOT_TOKEN in the environment\n");
        return 1;
    }
    WebhookServerOptions server_options;
    server_options.secret_token = env_or("WEBHOOK_SECRET", "");
    server_options.port = static_cast<std::uint16_t>(std::stoi(env_or("WEBHOOK_PORT", "8080")));
    server_options.logger = [](const std::string& message) { std::fprintf(stderr, "[listener] %s\n", message.c_str()); };

    BotOptions options;
    options.client.token = token;
    options.logger = [](const std::string& message) { std::fprintf(stderr, "[bot] %s\n", message.c_str()); };
    Bot bot(options);

    bot.dispatcher().on_command("start", [](Client& client, const Message& message, const CommandInvocation&) {
        reply_with_keyboard(client, message);
    });
    bot.dispatcher().on_command("ping", [](Client& client, const Message& message, const CommandInvocation&) {
        reply(client, message, "pong");
    });
    bot.dispatcher().on_message([](Client& client, const Message& message) {
        if (message.text) {
            reply(client, message, *message.text);
        }
    });
    bot.dispatcher().on_callback_query([](Client& client, const CallbackQuery& query) {
        AnswerCallbackQueryParams answer;
        answer.callback_query_id = query.id;
        answer.text = query.data.value_or("") == "ping" ? "pong" : "unknown";
        answerCallbackQuery(client, answer);
    });
    bot.dispatcher().on_error([](const std::exception& error) {
        std::fprintf(stderr, "[handler] %s\n", error.what());
    });

    // The listener shares the bot's client and dispatcher. The bot's getMe is not called in webhook mode.
    WebhookServer listener(bot.client(), bot.dispatcher(), server_options);
    std::signal(SIGINT, on_signal);
    listener.start();
    while (!g_interrupted.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
    listener.stop();
    return 0;
}
