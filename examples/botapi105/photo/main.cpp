// SPDX-License-Identifier: MIT
#include "../example_support.hpp"

#include <filesystem>
#include <fstream>
#include <iterator>

int main() {
    return demo::execute([] {
        namespace api = demo::api;

        const auto path = demo::require_env("BOT_PHOTO");
        const auto size = std::filesystem::file_size(path);

        if (size == 0 || size > 10 * 1024 * 1024) {
            throw std::runtime_error("Invalid photo size");
        }

        std::ifstream input(path, std::ios::binary);
        if (!input) {
            throw std::runtime_error("Cannot open photo");
        }

        api::FileUpload upload;
        upload.name = "picture";
        upload.filename =
            std::filesystem::path(path).filename().string();
        upload.data.assign(
            std::istreambuf_iterator<char>(input),
            std::istreambuf_iterator<char>());

        api::Bot bot(demo::options());

        bot.dispatcher().on_command(
            "photo", [upload](auto& client,
                              const auto& message,
                              const auto&) {
                if (!message.chat) return;

                client.call("sendPhoto", {
                    {"chat_id", message.chat->id},
                    {"photo", "attach://picture"},
                    {"caption", "Local photo upload"}
                }, {upload});
            });

        return demo::poll(bot);
    });
}
