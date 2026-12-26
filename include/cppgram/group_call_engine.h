// SPDX-License-Identifier: MIT
#pragma once
#include <cstdint>
#include <string>
#include <string_view>

namespace cppgram {
/// Implemented by the voice-engine integration. The adapter (not CppGram) owns the media state.
class GroupCallVoiceEngine {
public:
    virtual ~GroupCallVoiceEngine() = default;

    /// The join payload for phone.joinGroupCall.params. Called once per join, before the request is sent.
    virtual std::string join_payload() = 0;

    /// The audio ssrc that the last join_payload() declared. phone.leaveGroupCall needs it as `source`.
    virtual std::int32_t audio_source() const = 0;

    /// The server's connection parameters from the join result. Called once, after the join succeeded.
    virtual void apply_connection(std::string_view params_json) = 0;

    /// Stops media. Called on leave, after a failed join, and from the session destructor. Must be idempotent and must
    /// not throw.
    virtual void stop() noexcept = 0;
};

} // namespace cppgram
