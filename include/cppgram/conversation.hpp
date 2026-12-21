// SPDX-License-Identifier: MIT
// CppGram stable public header — Conversation manager.
//
// A Conversation is a scoped object for a back-and-forth exchange with a
// specific peer. It wraps the Client's update_gate subscription to block
// (synchronously) until the next incoming message from that peer matching
// an optional filter.
//
// Independent design — functionally inspired by Telethon's async Conversation
// context manager. CppGram's implementation is synchronous (no coroutines)
// using a std::condition_variable + scoped subscription to update_gate.
//
// Usage:
//   auto conv = client.conversation(peer);
//   conv.send_message("What's your name?");
//   auto reply = conv.wait_response(std::chrono::seconds(30));
//   if (reply) {
//       client.send_message(peer, "Hello, " + reply->text);
//   }
//
// Conversation is a move-only RAII type. Its destructor deregisters the
// update subscription.
#pragma once
#include <deque>

#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <memory>
#include <optional>
#include <string>

#include "cppgram/message_handle.hpp"
#include "cppgram/types.h"
#include "cppgram/filters.h"

namespace cppgram {

class Client; // forward

// ---------------------------------------------------------------------------
// Conversation — scoped peer-bound conversation object.
// ---------------------------------------------------------------------------
class Conversation {
public:
    /// Timeout type alias. Zero means wait indefinitely.
    using Duration = std::chrono::milliseconds;

    // Not copyable; moveable.
    Conversation(const Conversation&) = delete;
    Conversation& operator=(const Conversation&) = delete;
    Conversation(Conversation&& other) noexcept;
    Conversation& operator=(Conversation&&) = delete;

    /// Destructor: deregisters the update subscription from the Client.
    ~Conversation();

    // -------------------------------------------------------------------------
    // Sending
    // -------------------------------------------------------------------------

    /// Send a plain-text message to the conversation peer.
    /// Returns a NetworkMessageHandle so the caller can edit/delete/reply.
    NetworkMessageHandle send_message(const std::string& text);

    // -------------------------------------------------------------------------
    // Waiting
    // -------------------------------------------------------------------------

    /// Wait for the next incoming message from the conversation peer.
    /// Returns std::nullopt on timeout; throws on error.
    /// `timeout` of zero means wait indefinitely.
    std::optional<Message> wait_response(Duration timeout = Duration::zero());

    /// Wait for the next incoming message matching `filter`.
    /// Returns std::nullopt on timeout; throws on error.
    std::optional<Message> wait_response(filters::MessageFilter filter,
                                         Duration timeout = Duration::zero());

    /// Wait for a callback query from any inline button in this conversation.
    std::optional<CallbackQuery> wait_event(Duration timeout = Duration::zero());

    // -------------------------------------------------------------------------
    // Marks all pending events seen (clears the internal queue).
    // -------------------------------------------------------------------------
    void cancel();

    // -------------------------------------------------------------------------
    // The peer this conversation is scoped to.
    // -------------------------------------------------------------------------
    const PeerRef& peer() const noexcept { return peer_; }

private:
    friend class Client;

    struct State {
        std::mutex mutex;
        std::condition_variable cv;
        std::deque<Message> pending_message;
        std::deque<CallbackQuery> pending_callback;
        bool cancelled = false;
    };

    Conversation(Client& client, PeerRef peer);

    Client& client_;
    PeerRef peer_;
    std::shared_ptr<State> state_;

};

} // namespace cppgram
