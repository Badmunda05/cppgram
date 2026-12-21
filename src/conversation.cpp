// SPDX-License-Identifier: MIT
// CppGram — Conversation manager implementation.
//
// Independent implementation — not ported from Telethon or Grammers.
// See include/cppgram/conversation.hpp for design notes.

#include "cppgram/conversation.hpp"
#include "cppgram/client.h"

#include <algorithm>
#include <stdexcept>

namespace cppgram {

// ---------------------------------------------------------------------------
// Conversation — constructor / destructor / move
// ---------------------------------------------------------------------------

Conversation::Conversation(Client& client, PeerRef peer)
    : client_(client)
    , peer_(std::move(peer))
    , state_(std::make_shared<State>()) {}

Conversation::Conversation(Conversation&& other) noexcept
    : client_(other.client_)
    , peer_(std::move(other.peer_))
    , state_(std::move(other.state_)) {}

Conversation::~Conversation() {
    cancel();
}

// ---------------------------------------------------------------------------
// Sending
// ---------------------------------------------------------------------------

NetworkMessageHandle Conversation::send_message(const std::string& text) {
    Message sent = client_.send_message(peer_, text);
    return NetworkMessageHandle(client_, sent);
}

// ---------------------------------------------------------------------------
// Waiting
// ---------------------------------------------------------------------------

std::optional<Message> Conversation::wait_response(Duration timeout) {
    return wait_response(filters::all(), timeout);
}

std::optional<Message> Conversation::wait_response(filters::MessageFilter filter,
                                                     Duration timeout) {
    auto state = state_;
    if (!state) return std::nullopt;

    const auto deadline = std::chrono::steady_clock::now() + timeout;
    std::unique_lock<std::mutex> lock(state->mutex);

    for (;;) {
        auto ready = [&] {
            return state->cancelled || !state->pending_message.empty();
        };

        if (timeout == Duration::zero()) {
            state->cv.wait(lock, ready);
        } else if (!state->cv.wait_until(lock, deadline, ready)) {
            return std::nullopt;
        }

        if (state->cancelled) return std::nullopt;

        auto message = std::optional<Message>{
            std::move(state->pending_message.front())};
        state->pending_message.pop_front();

        lock.unlock();
        const bool matched = filter(*message);
        lock.lock();

        if (state->cancelled) return std::nullopt;
        if (matched) return message;

        if (timeout != Duration::zero() &&
            std::chrono::steady_clock::now() >= deadline) {
            return std::nullopt;
        }
    }
}

std::optional<CallbackQuery> Conversation::wait_event(Duration timeout) {
    auto state = state_;
    if (!state) return std::nullopt;

    std::unique_lock<std::mutex> lock(state->mutex);

    auto ready = [&] {
        return state->cancelled || !state->pending_callback.empty();
    };

    if (timeout == Duration::zero()) {
        state->cv.wait(lock, ready);
    } else if (!state->cv.wait_for(lock, timeout, ready)) {
        return std::nullopt;
    }

    if (state->cancelled) return std::nullopt;

    auto result = std::optional<CallbackQuery>{
        std::move(state->pending_callback.front())};
    state->pending_callback.pop_front();
    return result;
}

// ---------------------------------------------------------------------------
// Cancel
// ---------------------------------------------------------------------------

void Conversation::cancel() {
    auto state = state_;
    if (!state) return;

    {
        std::lock_guard<std::mutex> lock(state->mutex);
        state->cancelled = true;
        state->pending_message.clear();
        state->pending_callback.clear();
    }

    state->cv.notify_all();
}

Conversation Client::conversation(const PeerRef& peer) {
    Conversation conv(*this, peer);

    std::lock_guard<std::mutex> lock(conversations_mutex_);

    std::erase_if(conv_subscriptions_, [](const ConvSubscription& sub) {
        return sub.state.expired();
    });

    conv_subscriptions_.push_back({peer, conv.state_});
    return conv;
}

void Client::dispatch_callback_to_conversations(const CallbackQuery& query) {
    if (query.chat.id == 0) return;

    std::vector<std::shared_ptr<Conversation::State>> targets;

    {
        std::lock_guard<std::mutex> lock(conversations_mutex_);

        std::erase_if(conv_subscriptions_, [](const ConvSubscription& sub) {
            return sub.state.expired();
        });

        for (const auto& sub : conv_subscriptions_) {
            if (sub.peer.id == query.chat.id &&
                sub.peer.kind == query.chat.kind) {
                if (auto state = sub.state.lock()) {
                    targets.push_back(std::move(state));
                }
            }
        }
    }

    for (const auto& state : targets) {
        {
            std::lock_guard<std::mutex> lock(state->mutex);
            if (state->cancelled) continue;
            if (state->pending_callback.size() >= 1024) {
                state->cancelled = true;
                state->pending_message.clear();
                state->pending_callback.clear();
            } else {
                state->pending_callback.push_back(query);
            }
        }

        state->cv.notify_all();
    }
}

void Client::dispatch_to_conversations(const Message& msg) {
    if (msg.outgoing) return;

    std::vector<std::shared_ptr<Conversation::State>> targets;

    {
        std::lock_guard<std::mutex> lock(conversations_mutex_);

        std::erase_if(conv_subscriptions_, [](const ConvSubscription& sub) {
            return sub.state.expired();
        });

        for (const auto& sub : conv_subscriptions_) {
            if (sub.peer.id == msg.chat.id &&
                sub.peer.kind == msg.chat.kind) {
                if (auto state = sub.state.lock()) {
                    targets.push_back(std::move(state));
                }
            }
        }
    }

    for (const auto& state : targets) {
        {
            std::lock_guard<std::mutex> lock(state->mutex);
            if (state->cancelled) continue;
            if (state->pending_message.size() >= 1024) {
                state->cancelled = true;
                state->pending_message.clear();
                state->pending_callback.clear();
            } else {
                state->pending_message.push_back(msg);
            }
        }

        state->cv.notify_all();
    }
}

// ---------------------------------------------------------------------------
// Client — typed event handler registration (Phase B).
// These append to the new typed handler vectors; existing on_message()
// routes continue to work in parallel.
// ---------------------------------------------------------------------------

void Client::on_new_message(NewMessageHandler handler) {
    new_message_handlers_.push_back(std::move(handler));
}

void Client::on_message_edited(MessageEditedHandler handler) {
    message_edited_handlers_.push_back(std::move(handler));
}

void Client::on_message_deleted(MessageDeletedHandler handler) {
    message_deleted_handlers_.push_back(std::move(handler));
}

void Client::on_album(AlbumHandler handler) {
    album_handlers_.push_back(std::move(handler));
}

void Client::on_chat_action(ChatActionEventHandler handler) {
    chat_action_handlers_.push_back(std::move(handler));
}

void Client::on_chat_member_updated(ChatMemberUpdatedHandler handler) {
    chat_member_updated_handlers_.push_back(std::move(handler));
}

// ---------------------------------------------------------------------------
// dispatch_new_message_typed — fires typed NewMessageEvent handlers.
// Called from existing dispatch_message() after the existing route handlers.
// ---------------------------------------------------------------------------

void Client::dispatch_new_message_typed(const Message& msg) {
    // Fire conversation subscriptions first.
    dispatch_to_conversations(msg);

    // Album grouping: collect messages with grouped_id.
    // grouped_id is not present on the cppgram::Message high-level type (Phase B).
    // Album grouping via grouped_id is a Phase C/D item that operates at the MTProto
    // layer before translation; for now, every message goes to the typed handlers.

    // Fire NewMessageEvent handlers.
    if (!new_message_handlers_.empty()) {
        NewMessageEvent ev{msg, *this};
        for (auto& h : new_message_handlers_) {
            try { h(ev); } catch (...) {}
        }
    }
}

// ---------------------------------------------------------------------------
// dispatch_album — fires AlbumEvent handlers for a completed album.
// ---------------------------------------------------------------------------

void Client::dispatch_album(PendingAlbum& album) {
    if (album_handlers_.empty()) return;
    AlbumEvent ev{std::move(album.messages), album.grouped_id, *this};
    for (auto& h : album_handlers_) {
        try { h(ev); } catch (...) {}
    }
}

} // namespace cppgram
