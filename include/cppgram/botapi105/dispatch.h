// SPDX-License-Identifier: MIT
// Event dispatch and command routing of the independent Bot API 10.5 layer. Every Update field has a typed handler.
#pragma once

#include <exception>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "cppgram/botapi105/client.h"
#include "cppgram/botapi105/generated/schema_types.h"

namespace cppgram::botapi105 {

struct CommandInvocation {
    std::string command;     // lower case, without "/" and without "@botname"
    std::string arguments;   // text after the command, leading whitespace removed
};

// Reads a bot command that starts the text. Entity offsets and lengths are UTF-16 code units, as Telegram sends them.
// Returns nothing when the text does not start with a bot_command entity, or when the command names another bot.
// A command without "@name" is accepted. A command with "@name" is accepted only when name equals bot_username.
std::optional<CommandInvocation> parse_command(const std::string& text,
                                               const std::vector<std::shared_ptr<MessageEntity>>& entities,
                                               const std::string& bot_username);

// A handler for one kind of value. Handlers run on the thread that calls dispatch(), in registration order.
template <class T>
using Handler = std::function<void(Client&, const T&)>;

using UpdateHandler = Handler<Update>;
using MessageHandler = Handler<Message>;
using CommandHandler = std::function<void(Client&, const Message&, const CommandInvocation&)>;
using CallbackHandler = Handler<CallbackQuery>;
using ErrorHandler = std::function<void(const std::exception&)>;

class Dispatcher {
public:
    // Needed to route commands written as /command@botname. Bot::initialize sets it from getMe.
    void set_bot_username(std::string username);

    // Every update, before any kind-specific handler.
    void on_update(UpdateHandler handler);

    // message: plain messages that no command handled. Commands are routed by on_command.
    void on_message(MessageHandler handler);
    // name is matched case-insensitively and without the leading slash.
    void on_command(std::string name, CommandHandler handler);

    // One handler list per Update field, in the order of the Bot API 10.5 Update object.
    void on_edited_message(MessageHandler handler);
    void on_channel_post(MessageHandler handler);
    void on_edited_channel_post(MessageHandler handler);
    void on_business_connection(Handler<BusinessConnection> handler);
    void on_business_message(MessageHandler handler);
    void on_edited_business_message(MessageHandler handler);
    void on_deleted_business_messages(Handler<BusinessMessagesDeleted> handler);
    void on_guest_message(MessageHandler handler);
    void on_message_reaction(Handler<MessageReactionUpdated> handler);
    void on_message_reaction_count(Handler<MessageReactionCountUpdated> handler);
    void on_inline_query(Handler<InlineQuery> handler);
    void on_chosen_inline_result(Handler<ChosenInlineResult> handler);
    void on_callback_query(CallbackHandler handler);
    void on_widget_query(Handler<WidgetQuery> handler);
    void on_shared_widget_query(Handler<SharedWidgetQuery> handler);
    void on_shipping_query(Handler<ShippingQuery> handler);
    void on_pre_checkout_query(Handler<PreCheckoutQuery> handler);
    void on_purchased_paid_media(Handler<PaidMediaPurchased> handler);
    void on_poll(Handler<Poll> handler);
    void on_poll_answer(Handler<PollAnswer> handler);
    void on_my_chat_member(Handler<ChatMemberUpdated> handler);
    void on_chat_member(Handler<ChatMemberUpdated> handler);
    void on_chat_join_request(Handler<ChatJoinRequest> handler);
    void on_chat_boost(Handler<ChatBoostUpdated> handler);
    void on_removed_chat_boost(Handler<ChatBoostRemoved> handler);
    void on_managed_bot(Handler<ManagedBotUpdated> handler);
    void on_subscription(Handler<BotSubscriptionUpdated> handler);
    void on_stopped_message_generation(Handler<MessageGenerationStopped> handler);

    void on_error(ErrorHandler handler);

    // Routes one update. Handler exceptions go to the error handler and never escape. Safe from several threads.
    void dispatch(Client& client, const Update& update);

    // Reports an error that happened outside a handler, such as an update that could not be decoded.
    void report(const std::exception& error);

private:
    struct Routes {
        std::vector<UpdateHandler> update;
        std::vector<MessageHandler> message;
        std::map<std::string, CommandHandler> commands;
        std::vector<MessageHandler> edited_message;
        std::vector<MessageHandler> channel_post;
        std::vector<MessageHandler> edited_channel_post;
        std::vector<Handler<BusinessConnection>> business_connection;
        std::vector<MessageHandler> business_message;
        std::vector<MessageHandler> edited_business_message;
        std::vector<Handler<BusinessMessagesDeleted>> deleted_business_messages;
        std::vector<MessageHandler> guest_message;
        std::vector<Handler<MessageReactionUpdated>> message_reaction;
        std::vector<Handler<MessageReactionCountUpdated>> message_reaction_count;
        std::vector<Handler<InlineQuery>> inline_query;
        std::vector<Handler<ChosenInlineResult>> chosen_inline_result;
        std::vector<CallbackHandler> callback_query;
        std::vector<Handler<WidgetQuery>> widget_query;
        std::vector<Handler<SharedWidgetQuery>> shared_widget_query;
        std::vector<Handler<ShippingQuery>> shipping_query;
        std::vector<Handler<PreCheckoutQuery>> pre_checkout_query;
        std::vector<Handler<PaidMediaPurchased>> purchased_paid_media;
        std::vector<Handler<Poll>> poll;
        std::vector<Handler<PollAnswer>> poll_answer;
        std::vector<Handler<ChatMemberUpdated>> my_chat_member;
        std::vector<Handler<ChatMemberUpdated>> chat_member;
        std::vector<Handler<ChatJoinRequest>> chat_join_request;
        std::vector<Handler<ChatBoostUpdated>> chat_boost;
        std::vector<Handler<ChatBoostRemoved>> removed_chat_boost;
        std::vector<Handler<ManagedBotUpdated>> managed_bot;
        std::vector<Handler<BotSubscriptionUpdated>> subscription;
        std::vector<Handler<MessageGenerationStopped>> stopped_message_generation;
    };

    mutable std::mutex mutex_;
    std::string bot_username_;
    Routes routes_;
    ErrorHandler error_handler_;
};

}  // namespace cppgram::botapi105
