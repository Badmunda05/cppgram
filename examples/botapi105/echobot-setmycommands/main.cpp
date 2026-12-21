// SPDX-License-Identifier: MIT
#include "../example_support.hpp"

int main() {
    return demo::execute([] {
        namespace api = demo::api;
        api::Bot bot(demo::options());

        api::json commands = api::json::array({
            {{"command", "start"},
             {"description", "Open the command menu"}},
            {{"command", "status"},
             {"description", "Check bot availability"}}
        });

        bot.client().call(
            "setMyCommands",
            api::json{{"commands", commands}},
            {});

        bot.dispatcher().on_command(
            "start", [](auto& client, const auto& message,
                        const auto&) {
                demo::send(client, message,
                           "Send /status to check availability.");
            });

        bot.dispatcher().on_command(
            "status", [](auto& client, const auto& message,
                         const auto&) {
                demo::send(client, message, "Service available.");
            });

        bot.dispatcher().on_message(
            [](auto& client, const auto& message) {
                if (message.text) {
                    demo::send(client, message, *message.text);
                }
            });

        return demo::poll(bot);
    });
}
