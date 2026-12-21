// SPDX-License-Identifier: MIT
#include "../example_support.hpp"
#include <filesystem>

int main() {
    return demo::execute([] {
        namespace api = demo::api;

        const std::filesystem::path destination =
            demo::require_env("BOT_DOWNLOAD_DIR");

        std::filesystem::create_directories(destination);

        api::Bot bot(demo::options());

        bot.dispatcher().on_message(
            [destination](auto& client, const auto& message) {
                if (!message.document || !message.chat) return;

                const auto file = client.call("getFile", {
                    {"file_id", message.document->file_id}
                }, {});

                if (!file.contains("file_path") ||
                    !file.at("file_path").is_string()) {
                    demo::send(client, message,
                               "Download unavailable.");
                    return;
                }

                const auto filename =
                    std::to_string(message.chat->id) + "_" +
                    std::to_string(message.message_id) + ".bin";

                const auto output = destination / filename;

                if (std::filesystem::exists(output)) {
                    demo::send(client, message,
                               "File already exists.");
                    return;
                }

                client.download(
                    file.at("file_path").template get<std::string>(),
                    output.string());

                demo::send(client, message, "File saved.");
            });

        return demo::poll(bot);
    });
}
