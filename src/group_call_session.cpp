// GroupCallSession: the join/leave order around a GroupCallVoiceEngine. See cppgram/group_call.h for the failure rules.
#include "cppgram/group_call.h"

#include <stdexcept>
#include <utility>

namespace cppgram {

GroupCallSession::GroupCallSession(Client& client, GroupCallRef call, GroupCallVoiceEngine& engine)
    : client_(client)
    , call_(call)
    , engine_(engine) {
}

GroupCallSession::~GroupCallSession() {
    if (state_ == GroupCallState::Joined)
        engine_.stop();
}

GroupCallJoinResult GroupCallSession::join(const PeerRef& join_as, bool muted, std::optional<std::string> invite_hash) {
    if (state_ == GroupCallState::Joined)
        throw std::logic_error("GroupCallSession::join: already joined");

    GroupCallJoinRequest request;
    request.join_as = join_as;
    request.muted = muted;
    request.invite_hash = std::move(invite_hash);
    request.params_json = engine_.join_payload();
    const std::int32_t source = engine_.audio_source();
    request.source = source;

    bool remote_joined = false;
    try {
        GroupCallJoinResult result = client_.join_group_call(call_, request);
        remote_joined = true;
        engine_.apply_connection(result.params_json);
        source_ = source;
        state_ = GroupCallState::Joined;
        return result;
    } catch (...) {
        engine_.stop();
        if (remote_joined) {
            // Telegram accepted the join but the engine did not take the connection. Undo the server side too. The
            // original error is rethrown below, so a failure of this cleanup call does not replace it.
            try {
                client_.leave_group_call(call_, source);
            } catch (...) { }
        }
        throw;
    }
}

void GroupCallSession::leave() {
    if (state_ != GroupCallState::Joined)
        return;
    engine_.stop();
    client_.leave_group_call(call_, source_); // on failure the session stays Joined, so leave() can be retried
    state_ = GroupCallState::Idle;
}

} // namespace cppgram
