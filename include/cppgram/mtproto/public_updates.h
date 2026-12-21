// SPDX-License-Identifier: MIT
#pragma once
#include "cppgram/mtproto/public_client.h"

namespace cppgram::mtproto::public_api {
struct UpdateCursor {
    std::int32_t pts{}, qts{}, date{}, seq{};
};
inline UpdateCursor cursor_from(const tl::updates_State& state) {
    const auto& s = std::get<ty::updates_state>(state.value);
    return {s.pts, s.qts, s.date, s.seq};
}
template<class Session>
UpdateCursor get_update_cursor(Session& session) {
    return cursor_from(session.call(fn::updates_getState{}));
}
template<class Session>
tl::updates_Difference get_difference(Session& session, UpdateCursor cursor) {
    require(cursor.pts >= 0 && cursor.qts >= 0 && cursor.date >= 0, "invalid update cursor");
    fn::updates_getDifference r;
    r.pts = cursor.pts; r.qts = cursor.qts; r.date = cursor.date;
    return session.call(r);
}
// Calculate a candidate cursor after the caller has applied the entire batch.
// TooLong requires explicit resynchronization, not silent cursor advancement.
inline std::optional<UpdateCursor> next_cursor(UpdateCursor old, const tl::updates_Difference& result) {
    if (const auto* p = std::get_if<ty::updates_difference>(&result.value)) {
        if (!p->state) throw std::runtime_error("difference missing state");
        return cursor_from(*p->state);
    }
    if (const auto* p = std::get_if<ty::updates_differenceSlice>(&result.value)) {
        if (!p->intermediate_state) throw std::runtime_error("slice missing state");
        return cursor_from(*p->intermediate_state);
    }
    if (const auto* p = std::get_if<ty::updates_differenceEmpty>(&result.value)) {
        old.date = p->date; old.seq = p->seq; return old;
    }
    return std::nullopt;
}

struct ReceivedUpdate {
    Bytes raw;
    std::optional<tl::Updates> decoded;
    std::string decode_error;
};
inline ReceivedUpdate decode_update(Bytes body) {
    ReceivedUpdate result; result.raw = std::move(body);
    try {
        TlReader reader(result.raw);
        auto update = tl::Updates::read(reader);
        if (!reader.at_end()) throw std::runtime_error("trailing update bytes");
        result.decoded = std::move(update);
    } catch (const std::runtime_error& e) {
        result.decode_error = e.what();
    }
    return result;
}
// Nonblocking with respect to network; drains the engine's existing update queue.
// Decode failures return the original raw bytes, not silent data loss.
template<class Session>
std::vector<ReceivedUpdate> drain_updates(Session& session) {
    auto queue = session.take_updates();
    std::vector<ReceivedUpdate> events;
    events.reserve(queue.size());
    for (auto& raw : queue) events.push_back(decode_update(std::move(raw)));
    return events;
}
template<class Session>
std::vector<ReceivedUpdate> poll_updates(Session& session) {
    if (session.pending_update_count() == 0) session.process_one();
    return drain_updates(session);
}
} // namespace cppgram::mtproto::public_api
