// SPDX-License-Identifier: MIT
#include "cppgram/botapi105/dispatch.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <utility>

namespace cppgram::botapi105 {
namespace {

// Converts a UTF-16 code unit count into a byte offset in UTF-8 text. Invalid sequences count as one unit each.
// A 4-byte character is a surrogate pair (two units). It is never split: the conversion stops before it.
std::size_t utf16_to_byte(const std::string& text, std::int64_t units) {
    std::size_t byte = 0;
    std::int64_t counted = 0;
    while (byte < text.size() && counted < units) {
        const auto c = static_cast<unsigned char>(text[byte]);
        std::size_t length = 1;
        if (c >= 0xF0 && c <= 0xF7) {
            length = 4;
        } else if (c >= 0xE0) {
            length = 3;
        } else if (c >= 0xC0) {
            length = 2;
        }
        const std::int64_t width = (length == 4) ? 2 : 1;
        if (counted + width > units) {
            break;
        }
        counted += width;
        byte += length;
    }
    return std::min(byte, text.size());
}

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::string ltrim(const std::string& s) {
    std::size_t i = 0;
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r')) {
        ++i;
    }
    return s.substr(i);
}

}  // namespace

std::optional<CommandInvocation> parse_command(const std::string& text,
                                               const std::vector<std::shared_ptr<MessageEntity>>& entities,
                                               const std::string& bot_username) {
    for (const auto& entity : entities) {
        if (!entity || entity->type != "bot_command" || entity->offset != 0) {
            continue;
        }
        const std::size_t end = utf16_to_byte(text, entity->length);
        const std::string token = text.substr(0, end);
        if (token.size() < 2 || token.front() != '/') {
            return std::nullopt;
        }
        const std::string body = token.substr(1);
        std::string name = body;
        std::string mention;
        if (const auto at = body.find('@'); at != std::string::npos) {
            name = body.substr(0, at);
            mention = body.substr(at + 1);
        }
        if (!mention.empty() && lower(mention) != lower(bot_username)) {
            return std::nullopt;  // addressed to another bot, or the username is not known yet
        }
        return CommandInvocation{lower(name), ltrim(text.substr(end))};
    }
    return std::nullopt;
}

void Dispatcher::set_bot_username(std::string username) {
    std::lock_guard<std::mutex> lock(mutex_);
    bot_username_ = std::move(username);
}

void Dispatcher::on_update(UpdateHandler handler) {
    std::lock_guard<std::mutex> lock(mutex_);
    routes_.update.push_back(std::move(handler));
}

void Dispatcher::on_message(MessageHandler handler) {
    std::lock_guard<std::mutex> lock(mutex_);
    routes_.message.push_back(std::move(handler));
}

void Dispatcher::on_command(std::string name, CommandHandler handler) {
    std::lock_guard<std::mutex> lock(mutex_);
    routes_.commands[lower(std::move(name))] = std::move(handler);
}

#define CPPGRAM_BOTAPI105_ON(method, field, type) \
    void Dispatcher::method(type handler) {       \
        std::lock_guard<std::mutex> lock(mutex_); \
        routes_.field.push_back(std::move(handler)); \
    }

CPPGRAM_BOTAPI105_ON(on_edited_message, edited_message, MessageHandler)
CPPGRAM_BOTAPI105_ON(on_channel_post, channel_post, MessageHandler)
CPPGRAM_BOTAPI105_ON(on_edited_channel_post, edited_channel_post, MessageHandler)
CPPGRAM_BOTAPI105_ON(on_business_connection, business_connection, Handler<BusinessConnection>)
CPPGRAM_BOTAPI105_ON(on_business_message, business_message, MessageHandler)
CPPGRAM_BOTAPI105_ON(on_edited_business_message, edited_business_message, MessageHandler)
CPPGRAM_BOTAPI105_ON(on_deleted_business_messages, deleted_business_messages, Handler<BusinessMessagesDeleted>)
CPPGRAM_BOTAPI105_ON(on_guest_message, guest_message, MessageHandler)
CPPGRAM_BOTAPI105_ON(on_message_reaction, message_reaction, Handler<MessageReactionUpdated>)
CPPGRAM_BOTAPI105_ON(on_message_reaction_count, message_reaction_count, Handler<MessageReactionCountUpdated>)
CPPGRAM_BOTAPI105_ON(on_inline_query, inline_query, Handler<InlineQuery>)
CPPGRAM_BOTAPI105_ON(on_chosen_inline_result, chosen_inline_result, Handler<ChosenInlineResult>)
CPPGRAM_BOTAPI105_ON(on_widget_query, widget_query, Handler<WidgetQuery>)
CPPGRAM_BOTAPI105_ON(on_shared_widget_query, shared_widget_query, Handler<SharedWidgetQuery>)
CPPGRAM_BOTAPI105_ON(on_shipping_query, shipping_query, Handler<ShippingQuery>)
CPPGRAM_BOTAPI105_ON(on_pre_checkout_query, pre_checkout_query, Handler<PreCheckoutQuery>)
CPPGRAM_BOTAPI105_ON(on_purchased_paid_media, purchased_paid_media, Handler<PaidMediaPurchased>)
CPPGRAM_BOTAPI105_ON(on_poll, poll, Handler<Poll>)
CPPGRAM_BOTAPI105_ON(on_poll_answer, poll_answer, Handler<PollAnswer>)
CPPGRAM_BOTAPI105_ON(on_my_chat_member, my_chat_member, Handler<ChatMemberUpdated>)
CPPGRAM_BOTAPI105_ON(on_chat_member, chat_member, Handler<ChatMemberUpdated>)
CPPGRAM_BOTAPI105_ON(on_chat_join_request, chat_join_request, Handler<ChatJoinRequest>)
CPPGRAM_BOTAPI105_ON(on_chat_boost, chat_boost, Handler<ChatBoostUpdated>)
CPPGRAM_BOTAPI105_ON(on_removed_chat_boost, removed_chat_boost, Handler<ChatBoostRemoved>)
CPPGRAM_BOTAPI105_ON(on_managed_bot, managed_bot, Handler<ManagedBotUpdated>)
CPPGRAM_BOTAPI105_ON(on_subscription, subscription, Handler<BotSubscriptionUpdated>)
CPPGRAM_BOTAPI105_ON(on_stopped_message_generation, stopped_message_generation, Handler<MessageGenerationStopped>)

#undef CPPGRAM_BOTAPI105_ON

void Dispatcher::on_callback_query(CallbackHandler handler) {
    std::lock_guard<std::mutex> lock(mutex_);
    routes_.callback_query.push_back(std::move(handler));
}

void Dispatcher::on_error(ErrorHandler handler) {
    std::lock_guard<std::mutex> lock(mutex_);
    error_handler_ = std::move(handler);
}

void Dispatcher::report(const std::exception& error) {
    ErrorHandler handler;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        handler = error_handler_;
    }
    if (handler) {
        try {
            handler(error);
        } catch (...) {
            // An error handler must not break the polling loop.
        }
    }
}

void Dispatcher::dispatch(Client& client, const Update& update) {
    // Copy the routes under the lock once. Handlers then run without holding it, so a handler may register handlers
    // or call stop() without deadlocking.
    Routes routes;
    std::string username;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        routes = routes_;
        username = bot_username_;
    }

    // Runs every handler of one list on one value. A throwing handler is reported and the next one still runs.
    auto run = [this, &client](const auto& handlers, const auto& value) {
        for (const auto& handler : handlers) {
            try {
                handler(client, value);
            } catch (const std::exception& error) {
                report(error);
            }
        }
    };

    run(routes.update, update);

    if (update.message) {
        const Message& message = *update.message;
        bool handled = false;
        if (message.text) {
            if (const auto command = parse_command(*message.text, message.entities, username)) {
                if (const auto it = routes.commands.find(command->command); it != routes.commands.end()) {
                    handled = true;
                    try {
                        it->second(client, message, *command);
                    } catch (const std::exception& error) {
                        report(error);
                    }
                }
            }
        }
        if (!handled) {
            run(routes.message, message);
        }
    }

    if (update.edited_message) run(routes.edited_message, *update.edited_message);
    if (update.channel_post) run(routes.channel_post, *update.channel_post);
    if (update.edited_channel_post) run(routes.edited_channel_post, *update.edited_channel_post);
    if (update.business_connection) run(routes.business_connection, *update.business_connection);
    if (update.business_message) run(routes.business_message, *update.business_message);
    if (update.edited_business_message) run(routes.edited_business_message, *update.edited_business_message);
    if (update.deleted_business_messages) run(routes.deleted_business_messages, *update.deleted_business_messages);
    if (update.guest_message) run(routes.guest_message, *update.guest_message);
    if (update.message_reaction) run(routes.message_reaction, *update.message_reaction);
    if (update.message_reaction_count) run(routes.message_reaction_count, *update.message_reaction_count);
    if (update.inline_query) run(routes.inline_query, *update.inline_query);
    if (update.chosen_inline_result) run(routes.chosen_inline_result, *update.chosen_inline_result);
    if (update.callback_query) run(routes.callback_query, *update.callback_query);
    if (update.widget_query) run(routes.widget_query, *update.widget_query);
    if (update.shared_widget_query) run(routes.shared_widget_query, *update.shared_widget_query);
    if (update.shipping_query) run(routes.shipping_query, *update.shipping_query);
    if (update.pre_checkout_query) run(routes.pre_checkout_query, *update.pre_checkout_query);
    if (update.purchased_paid_media) run(routes.purchased_paid_media, *update.purchased_paid_media);
    if (update.poll) run(routes.poll, *update.poll);
    if (update.poll_answer) run(routes.poll_answer, *update.poll_answer);
    if (update.my_chat_member) run(routes.my_chat_member, *update.my_chat_member);
    if (update.chat_member) run(routes.chat_member, *update.chat_member);
    if (update.chat_join_request) run(routes.chat_join_request, *update.chat_join_request);
    if (update.chat_boost) run(routes.chat_boost, *update.chat_boost);
    if (update.removed_chat_boost) run(routes.removed_chat_boost, *update.removed_chat_boost);
    if (update.managed_bot) run(routes.managed_bot, *update.managed_bot);
    if (update.subscription) run(routes.subscription, *update.subscription);
    if (update.stopped_message_generation) run(routes.stopped_message_generation, *update.stopped_message_generation);
}

}  // namespace cppgram::botapi105
