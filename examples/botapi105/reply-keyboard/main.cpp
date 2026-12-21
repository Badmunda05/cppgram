// SPDX-License-Identifier: MIT
#include "../example_support.hpp"

int main() {
    return demo::execute([] {
        namespace api = demo::api;
        api::Bot bot(demo::options());

        bot.dispatcher().on_command(
            "start", [](auto& client, const auto& message,
                        const auto&) {
                if (!message.chat) return;

                api::json keyboard = api::json::array({
                    api::json::array({
                        {{"text", "Status"}},
                        {{"text", "Close"}}
                    })
                });

                client.call("sendMessage", {
                    {"chat_id", message.chat->id},
                    {"text", "Select an option."},
                    {"reply_markup", {
                        {"keyboard", keyboard},
                        {"resize_keyboard", true}
                    }}
                }, {});
            });

        bot.dispatcher().on_message(
            [](auto& client, const auto& message) {
                if (!message.text || !message.chat) return;

                if (*message.text == "Close") {
                    client.call("sendMessage", {
                        {"chat_id", message.chat->id},
                        {"text", "Keyboard closed."},
                        {"reply_markup", {
                            {"remove_keyboard", true}
                        }}
                    }, {});
                } else if (*message.text == "Status") {
                    demo::send(client, message, "Bot available.");
                } else {
                    demo::send(client, message,
                               "Use /start to open the keyboard.");
                }
            });

        return demo::poll(bot);
    });
}
