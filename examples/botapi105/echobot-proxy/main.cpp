// SPDX-License-Identifier: MIT
#include "../example_support.hpp"

int main() {
    return demo::execute([] {
        auto config = demo::options();
        config.client.proxy = demo::require_env("BOT_PROXY");

        demo::api::Bot bot(config);

        bot.dispatcher().on_message(
            [](auto& client, const auto& message) {
                if (message.text) {
                    demo::send(client, message, *message.text);
                }
            });

        return demo::poll(bot);
    });
}
