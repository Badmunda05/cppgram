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

                api::json buttons = api::json::array({
                    api::json::array({
                        {{"text", "Confirm"},
                         {"callback_data", "confirm"}},
                        {{"text", "Cancel"},
                         {"callback_data", "cancel"}}
                    })
                });

                client.call("sendMessage", {
                    {"chat_id", message.chat->id},
                    {"text", "Choose an action."},
                    {"reply_markup", {
                        {"inline_keyboard", buttons}
                    }}
                }, {});
            });

        bot.dispatcher().on_callback_query(
            [](auto& client, const auto& query) {
                const auto action = query.data.value_or("");

                api::AnswerCallbackQueryParams answer;
                answer.callback_query_id = query.id;
                answer.text = action == "confirm"
                    ? "Confirmed"
                    : action == "cancel"
                        ? "Cancelled" : "Unknown action";

                api::answerCallbackQuery(client, answer);
            });

        return demo::poll(bot);
    });
}
