// SPDX-License-Identifier: MIT
// CppGram stable public header — smart message handles.
//
// A MessageHandle represents a sent or received Telegram message in one of two modes:
//
//   PureMessageHandle   — holds a copy of the Message struct; no network access.
//                         Used when the caller only needs to read message fields.
//
//   NetworkMessageHandle — holds the peer + message ID; defers edit/reply/delete
//                          to network calls on the Client. Used when the caller
//                          intends to mutate or reply to the message.
//
// MessageHandle = std::variant<PureMessageHandle, NetworkMessageHandle>
//
// Independent design — no source copied from Telethon or Grammers.
//
// Usage:
//   // Obtain from a send call:
//   cppgram::NetworkMessageHandle h = client.send_message(peer, "hello");
//   h.edit("hello, world!");
//   h.reply("PS: hi!");
//   h.delete_message();
//
//   // Wrap an incoming message for read-only inspection:
//   cppgram::PureMessageHandle p{incoming_msg};
//   std::cout << p.message.text << "\n";
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <variant>

#include "cppgram/types.h"

namespace cppgram {

class Client; // forward

// ---------------------------------------------------------------------------
// PureMessageHandle — read-only copy of a Message, no network.
// ---------------------------------------------------------------------------
struct PureMessageHandle {
    Message message; ///< Full message data.

    PureMessageHandle() = default;
    explicit PureMessageHandle(Message m) : message(std::move(m)) {}

    std::int32_t id()   const noexcept { return message.id; }
    PeerRef      peer() const noexcept { return message.chat; }
    bool         valid() const noexcept { return message.id != 0; }
};

// ---------------------------------------------------------------------------
// NetworkMessageHandle — deferred-network message reference.
// Holds the minimum needed to issue follow-up network calls.
// The Client reference must remain valid for the lifetime of this handle.
// ---------------------------------------------------------------------------
class NetworkMessageHandle {
public:
    NetworkMessageHandle() = default;

    /// Construct from a sent Message and the Client that sent it.
    NetworkMessageHandle(Client& client, const Message& sent)
        : client_(&client), peer_(sent.chat), id_(sent.id) {}

    /// Construct from a peer + message ID (for handles built from incoming messages).
    NetworkMessageHandle(Client& client, PeerRef peer, std::int32_t id)
        : client_(&client), peer_(std::move(peer)), id_(id) {}

    std::int32_t id()   const noexcept { return id_; }
    PeerRef      peer() const noexcept { return peer_; }
    bool         valid() const noexcept { return id_ != 0 && client_ != nullptr; }

    /// Edit the message text. Returns the updated Message.
    /// Throws if no network connection or message was not sent by this account.
    Message edit(const std::string& text) const;

    /// Send a reply to this message. Returns a new NetworkMessageHandle.
    NetworkMessageHandle reply(const std::string& text) const;

    /// Delete this message. `revoke` = true also deletes it for the other party.
    void delete_message(bool revoke = true) const;

    /// Pin this message. `silent` = true suppresses the service message.
    void pin(bool silent = false) const;

    /// Unpin this message.
    void unpin() const;

    /// Forward this message to another peer. Returns the forwarded Message.
    Message forward_to(const PeerRef& target) const;

private:
    Client*      client_ = nullptr;
    PeerRef      peer_;
    std::int32_t id_     = 0;
};

// ---------------------------------------------------------------------------
// MessageHandle — discriminated union of the two handle types.
// ---------------------------------------------------------------------------
using MessageHandle = std::variant<PureMessageHandle, NetworkMessageHandle>;

// ---------------------------------------------------------------------------
// Free-function helpers that work on either handle type.
// ---------------------------------------------------------------------------

/// Returns the message ID regardless of handle kind.
inline std::int32_t message_id(const MessageHandle& h) noexcept {
    return std::visit([](const auto& x) noexcept { return x.id(); }, h);
}

/// Returns the peer regardless of handle kind.
inline PeerRef message_peer(const MessageHandle& h) noexcept {
    return std::visit([](const auto& x) noexcept { return x.peer(); }, h);
}

/// Returns true if the handle refers to a valid, non-empty message.
inline bool message_valid(const MessageHandle& h) noexcept {
    return std::visit([](const auto& x) noexcept { return x.valid(); }, h);
}

} // namespace cppgram
