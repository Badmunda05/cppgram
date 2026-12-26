#pragma once

/**
 * @file group_call.h
 * @brief Voice-engine adapter and join/leave session for Telegram group calls.
 *
 * Boundary:
 *   - CppGram (Client::join_group_call, leave_group_call, on_group_call_event): MTProto group-call signaling.
 *   - A voice engine (NTgCalls or any other, behind GroupCallVoiceEngine): media, codecs, transport, and the join
 *     payload. CppGram never parses the payload or the connection parameters. They are opaque strings.
 *   - GroupCallSession: the order of the steps. Join asks the engine for the payload, sends it, and hands the server's
 *     answer back to the engine. Leave stops the engine, then tells Telegram.
 *
 * Threading: a GroupCallSession and its engine are used from one thread. The Client's usual rules apply.
 */

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "cppgram/client.h"
#include "cppgram/group_call_engine.h"

namespace cppgram {

enum class GroupCallState : std::uint8_t {
    Idle, ///< Never joined, or left (see leave()).
    Joined, ///< join() succeeded; the engine has the connection parameters.
};

/**
 * One join of one group call, driven through a GroupCallVoiceEngine.
 *
 * Failure rules:
 *   - join() that throws leaves the session Idle. The engine is stopped. An RPC error means Telegram rejected the join:
 *     nothing is undone. If Telegram accepted the join but the engine then rejected the connection parameters, the
 *     session sends phone.leaveGroupCall. If Client::join_group_call finds the accepted response itself unusable, it
 *     undoes the join and the session sends nothing more. In every case the original error is rethrown. A failure of
 *     the cleanup call is not reported, so check the account's call state after this case.
 *   - leave() that throws keeps the session Joined. The engine is already stopped, so leave() can be called again.
 *   - The destructor stops the engine. It does not send phone.leaveGroupCall, because it cannot report a failure.
 */
class GroupCallSession {
public:
    GroupCallSession(Client& client, GroupCallRef call, GroupCallVoiceEngine& engine);
    ~GroupCallSession();

    GroupCallSession(const GroupCallSession&) = delete;
    GroupCallSession& operator=(const GroupCallSession&) = delete;

    /// Joins the call as join_as. Throws std::logic_error when already joined. Other errors are described above.
    GroupCallJoinResult join(const PeerRef& join_as, bool muted = false,
                             std::optional<std::string> invite_hash = std::nullopt);

    /// Stops the engine, then sends phone.leaveGroupCall. A no-op when not joined.
    void leave();

    [[nodiscard]] GroupCallState state() const noexcept {
        return state_;
    }
    [[nodiscard]] bool joined() const noexcept {
        return state_ == GroupCallState::Joined;
    }
    [[nodiscard]] const GroupCallRef& call() const noexcept {
        return call_;
    }

private:
    Client& client_;
    GroupCallRef call_;
    GroupCallVoiceEngine& engine_;
    GroupCallState state_ = GroupCallState::Idle;
    std::int32_t source_ = 0;
};

} // namespace cppgram
