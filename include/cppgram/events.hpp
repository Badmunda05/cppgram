// SPDX-License-Identifier: MIT
// CppGram stable public header — typed event structs.
//
// Each struct wraps one kind of Telegram update in a strongly-typed form.
// Handlers registered with Client::on<Event>() receive a const reference
// to the appropriate event struct.
//
// Independent design — functionally inspired by Telethon's event system;
// no source code copied or translated.
//
// Usage:
//   client.on_new_message([](const cppgram::NewMessageEvent& e) {
//       if (e.message.text == "ping") e.client.send_message(e.message.peer_id, "pong");
//   });
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "cppgram/types.h"

namespace cppgram {

// Forward-declare Client so event structs can hold a reference back.
class Client;

// ---------------------------------------------------------------------------
// NewMessageEvent — fired for every new incoming or outgoing message.
// ---------------------------------------------------------------------------
struct NewMessageEvent {
    const Message& message;
    Client& client;

    /// True when the message was sent by the logged-in account.
    bool is_outgoing() const noexcept { return message.outgoing; }

    /// True when the message was sent by a bot.
    bool is_from_bot() const noexcept;

    // The peer this message was sent to (chat or user).
    const PeerRef& peer() const noexcept { return message.chat; }
};

// ---------------------------------------------------------------------------
// MessageEditedEvent — fired when a message is edited.
// ---------------------------------------------------------------------------
struct MessageEditedEvent {
    const Message& message; ///< The message after editing.
    Client& client;

    const PeerRef& peer() const noexcept { return message.chat; }
};

// ---------------------------------------------------------------------------
// MessageDeletedEvent — fired when messages are deleted.
// ---------------------------------------------------------------------------
struct MessageDeletedEvent {
    std::vector<std::int32_t> message_ids; ///< IDs of deleted messages.
    std::optional<PeerRef>    channel;     ///< Set for channel messages; nullopt for private/groups.
    Client& client;
};

// ---------------------------------------------------------------------------
// AlbumEvent — fired when a grouped (album) message set is complete.
// All messages share the same grouped_id. Arrival within a 500 ms window
// is collected before the event fires.
// ---------------------------------------------------------------------------
struct AlbumEvent {
    std::vector<Message> messages; ///< All album messages, in send order.
    std::int64_t         grouped_id = 0;
    Client& client;

    const PeerRef& peer() const noexcept { return messages.front().chat; }
};

// ---------------------------------------------------------------------------
// CallbackQueryEvent — fired when a user clicks an inline keyboard button.
// ---------------------------------------------------------------------------
struct CallbackQueryEvent {
    const CallbackQuery& query;
    Client& client;

    /// Reply to this callback query (sends a toast notification to the user).
    /// Equivalent to client.answer_callback_query(query.id, text, show_alert).
    void answer(const std::string& text = "", bool show_alert = false) const;
};

// ---------------------------------------------------------------------------
// InlineQueryEvent — fired when a user types @bot in a chat.
// ---------------------------------------------------------------------------
struct InlineQueryEvent {
    const InlineQuery& query;
    Client& client;
};

// ---------------------------------------------------------------------------
// ChatActionEvent — fired for typing, photo upload, etc. notifications.
// ---------------------------------------------------------------------------
struct ChatActionEvent {
    PeerRef from;
    PeerRef chat;
    ChatAction action = ChatAction::Typing;
    Client& client;
};

// ---------------------------------------------------------------------------
// ChatMemberUpdatedEvent — fired when a member's status changes in a chat.
// ---------------------------------------------------------------------------
struct ChatMemberUpdatedEvent {
    const ChatMemberUpdate& update;
    Client& client;
};

// ---------------------------------------------------------------------------
// Handler type aliases for the new typed events.
// These match the signature expected by Client::on<Event>().
// ---------------------------------------------------------------------------
using NewMessageHandler         = std::function<void(const NewMessageEvent&)>;
using MessageEditedHandler      = std::function<void(const MessageEditedEvent&)>;
using MessageDeletedHandler     = std::function<void(const MessageDeletedEvent&)>;
using AlbumHandler              = std::function<void(const AlbumEvent&)>;
using CallbackQueryEventHandler = std::function<void(const CallbackQueryEvent&)>;
using InlineQueryEventHandler   = std::function<void(const InlineQueryEvent&)>;
using ChatActionEventHandler    = std::function<void(const ChatActionEvent&)>;
using ChatMemberUpdatedHandler  = std::function<void(const ChatMemberUpdatedEvent&)>;

} // namespace cppgram
