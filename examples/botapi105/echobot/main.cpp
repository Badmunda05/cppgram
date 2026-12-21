// SPDX-License-Identifier: MIT
#include "../example_support.hpp"

int main() {
    return demo::execute([] {
        demo::api::Bot bot(demo::options());

        bot.dispatcher().on_message(
            [](auto& client, const auto& message) {
                if (message.text && !message.text->empty()) {
                    demo::send(client, message, *message.text);
                }
            });

        return demo::poll(bot);
    });
}
