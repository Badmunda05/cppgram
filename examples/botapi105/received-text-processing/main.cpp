// SPDX-License-Identifier: MIT
#include "../example_support.hpp"

#include <sstream>

int main() {
    return demo::execute([] {
        demo::api::Bot bot(demo::options());

        bot.dispatcher().on_message(
            [](auto& client, const auto& message) {
                if (!message.text) return;

                std::istringstream stream(*message.text);
                std::string word;
                std::size_t words = 0;

                while (stream >> word) {
                    ++words;
                }

                demo::send(client, message,
                    "Words: " + std::to_string(words) +
                    "\nUTF-8 bytes: " +
                    std::to_string(message.text->size()));
            });

        return demo::poll(bot);
    });
}
