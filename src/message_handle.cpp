// SPDX-License-Identifier: MIT
// CppGram — NetworkMessageHandle implementation.
//
// Independent implementation — not ported from Telethon or Grammers.
// See include/cppgram/message_handle.hpp for design notes.

#include "cppgram/message_handle.hpp"
#include "cppgram/client.h"

namespace cppgram {

// ---------------------------------------------------------------------------
// NetworkMessageHandle — deferred-network operations.
// Each method delegates to the corresponding Client method, threading
// the stored peer + message ID.
// ---------------------------------------------------------------------------

Message NetworkMessageHandle::edit(const std::string& text) const {
    return client_->edit_message(peer_, id_, text);
}

NetworkMessageHandle NetworkMessageHandle::reply(const std::string& text) const {
    Message sent = client_->send_message(peer_, text, id_);
    return NetworkMessageHandle(*client_, sent);
}

void NetworkMessageHandle::delete_message(bool revoke) const {
    client_->delete_messages(peer_, {id_}, revoke);
}

void NetworkMessageHandle::pin(bool silent) const {
    client_->pin_message(peer_, id_, silent);
}

void NetworkMessageHandle::unpin() const {
    client_->unpin_message(peer_, id_);
}

Message NetworkMessageHandle::forward_to(const PeerRef& target) const {
    // forward_messages returns a vector; we forwarded exactly one message.
    auto fwd = client_->forward_messages(peer_, target, {id_});
    if (fwd.empty()) {
        return {};
    }
    return fwd.front();
}

} // namespace cppgram
