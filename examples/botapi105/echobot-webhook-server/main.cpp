// SPDX-License-Identifier: MIT
#include "../example_support.hpp"
#include "cppgram/botapi105/webhook_server.h"

int main() {
    return demo::execute([] {
        namespace api = demo::api;

        api::Bot bot(demo::options());
        api::WebhookServerOptions settings;

        settings.secret_token =
            demo::require_env("WEBHOOK_SECRET");

        if (const char* port = std::getenv("WEBHOOK_PORT")) {
            const auto number = std::stoul(port);
            if (number == 0 || number > 65535) {
                throw std::runtime_error("Invalid port");
            }
            settings.port = static_cast<std::uint16_t>(number);
        }

        bot.dispatcher().on_message(
            [](auto& client, const auto& message) {
                if (message.text) {
                    demo::send(client, message, *message.text);
                }
            });

        demo::install_error_handler(bot);

        api::WebhookServer server(
            bot.client(), bot.dispatcher(), settings);

        std::signal(SIGINT, demo::interrupt);
        std::signal(SIGTERM, demo::interrupt);

        server.start();

        while (!demo::interrupted) {
            std::this_thread::sleep_for(
                std::chrono::milliseconds(100));
        }

        server.stop();
        return 0;
    });
}
