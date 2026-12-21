// Group call signaling: phone.getGroupCall / joinGroupCall / leaveGroupCall, the lookup of a chat's active call, and typed
// group-call events. Media is not handled here; the join payload and connection parameters are passed through unchanged.
#include <mutex>
#include <stdexcept>
#include <unordered_map>
#include <variant>

#include "cppgram/client.h"
#include "cppgram/convert.h"
#include "cppgram/errors.h"
#include "cppgram/mtproto/schema/api.h"

namespace cppgram {
namespace {

namespace fn = mtproto::tl::functions;
namespace ty = mtproto::tl::types;
namespace tl = mtproto::tl;

tl::InputGroupCall input_call(const GroupCallRef& call) {
    ty::inputGroupCall c;
    c.id = call.id;
    c.access_hash = call.access_hash;
    return tl::InputGroupCall { c };
}

// Only the inputGroupCall form carries an id and access hash. Slugs and invite messages are not joinable here.
std::optional<GroupCallRef> ref_of(const tl::InputGroupCall& call) {
    const auto* c = std::get_if<ty::inputGroupCall>(&call.value);
    if (c == nullptr)
        return std::nullopt;
    return GroupCallRef { c->id, c->access_hash };
}

// DataJSON is a variant over dataJSON. Returns its string, or empty when the variant is not dataJSON.
std::string json_string(const std::shared_ptr<tl::DataJSON>& d) {
    if (!d)
        return {};
    const auto* j = std::get_if<ty::dataJSON>(&d->value);
    return j == nullptr ? std::string {} : j->data;
}

GroupCallInfo info_of(const ty::groupCall& g) {
    GroupCallInfo out;
    out.ref = GroupCallRef { g.id, g.access_hash };
    out.title = g.title.value_or("");
    out.participants_count = g.participants_count;
    out.version = g.version;
    out.creator = g.creator;
    out.join_muted = g.join_muted;
    out.can_change_join_muted = g.can_change_join_muted;
    out.rtmp_stream = g.rtmp_stream;
    out.listeners_hidden = g.listeners_hidden;
    out.schedule_date = g.schedule_date;
    out.invite_link = g.invite_link;
    return out;
}

GroupCallParticipantInfo participant_info(const ty::groupCallParticipant& gpart, const detail::PeerCache& cache) {
    GroupCallParticipantInfo info;
    info.peer = detail::peer_from_tl(*gpart.peer, cache);
    info.date = gpart.date;
    info.active_date = gpart.active_date;
    info.source = gpart.source;
    info.volume = gpart.volume;
    if (gpart.about)
        info.about = *gpart.about;
    info.muted = gpart.muted;
    info.left = gpart.left;
    info.can_self_unmute = gpart.can_self_unmute;
    info.just_joined = gpart.just_joined;
    info.muted_by_you = gpart.muted_by_you;
    info.volume_by_admin = gpart.volume_by_admin;
    info.self = gpart.self;
    info.video_joined = gpart.video_joined;
    info.has_video = gpart.video.has_value();
    info.has_presentation = gpart.presentation.has_value();
    info.raise_hand_rating = gpart.raise_hand_rating;
    info.paid_stars_total = gpart.paid_stars_total;
    return info;
}

// Per-client state for on_group_call_event. Lives in the raw-update handler, so it is owned by one Client and shared by
// nothing else. The mutex covers the version maps; handlers run without it held.
struct GroupCallTracker {
    std::mutex mu;
    std::unordered_map<std::int64_t, std::int32_t> call_version; // last delivered groupCall.version per call
    std::unordered_map<std::int64_t, std::int32_t> participants_version; // last delivered participants version per call
};

} // namespace

std::optional<GroupCallRef> Client::find_group_call(const PeerRef& chat) {
    require_session();
    std::optional<std::shared_ptr<tl::InputGroupCall>> call;
    if (chat.kind == PeerKind::Chat) {
        fn::messages_getFullChat req;
        req.chat_id = chat.id;
        const tl::messages_ChatFull full = call_rpc(req);
        const auto* mcf = std::get_if<ty::messages_chatFull>(&full.value);
        if (mcf == nullptr || !mcf->full_chat)
            throw errors::Error(errors::Category::Serialization, "messages.getFullChat returned no chat");
        cache_users_chats(mcf->users, mcf->chats);
        const auto* cf = std::get_if<ty::chatFull>(&mcf->full_chat->value);
        if (cf == nullptr)
            throw errors::Error(errors::Category::Serialization, "unexpected chatFull variant");
        call = cf->call;
    } else if (chat.kind == PeerKind::Channel) {
        fn::channels_getFullChannel req;
        req.channel
            = std::make_shared<tl::InputChannel>(tl::InputChannel { ty::inputChannel { chat.id, chat.access_hash } });
        const tl::messages_ChatFull full = call_rpc(req);
        const auto* mcf = std::get_if<ty::messages_chatFull>(&full.value);
        if (mcf == nullptr || !mcf->full_chat)
            throw errors::Error(errors::Category::Serialization, "channels.getFullChannel returned no chat");
        cache_users_chats(mcf->users, mcf->chats);
        const auto* cf = std::get_if<ty::channelFull>(&mcf->full_chat->value);
        if (cf == nullptr)
            throw errors::Error(errors::Category::Serialization, "unexpected channelFull variant");
        call = cf->call;
    } else {
        throw std::invalid_argument("find_group_call: a user cannot have a group call");
    }
    if (!call || !*call)
        return std::nullopt;
    return ref_of(**call);
}

GroupCallInfo Client::get_group_call(const GroupCallRef& call, std::int32_t limit) {
    require_session();
    fn::phone_getGroupCall req;
    req.call = std::make_shared<tl::InputGroupCall>(input_call(call));
    req.limit = limit;
    const tl::phone_GroupCall result = call_rpc(req);
    const auto* gc = std::get_if<ty::phone_groupCall>(&result.value);
    if (gc == nullptr || !gc->call)
        throw errors::Error(errors::Category::Serialization, "unexpected phone.GroupCall variant");
    cache_users_chats(gc->users, gc->chats);
    const auto* g = std::get_if<ty::groupCall>(&gc->call->value);
    if (g == nullptr)
        throw errors::Error(errors::Category::Rpc, "the group call has ended");
    return info_of(*g);
}

GroupCallJoinResult Client::join_group_call(const GroupCallRef& call, const GroupCallJoinRequest& request) {
    require_session();
    if (request.params_json.empty()) {
        throw std::invalid_argument(
            "join_group_call: params_json is empty; the voice engine must supply the join payload");
    }
    if (joined_group_call_) {
        throw std::logic_error("join_group_call: this client already joined a group call; leave it first");
    }
    fn::phone_joinGroupCall req;
    req.muted = request.muted;
    req.video_stopped = request.video_stopped;
    req.call = std::make_shared<tl::InputGroupCall>(input_call(call));
    req.join_as = std::make_shared<tl::InputPeer>(input_peer(request.join_as));
    if (request.invite_hash)
        req.invite_hash = *request.invite_hash;
    ty::dataJSON params;
    params.data = request.params_json;
    req.params = std::make_shared<tl::DataJSON>(tl::DataJSON { params });

    // An RPC error means Telegram rejected the join, so there is nothing to undo and the error propagates unchanged.
    // Transport errors here leave the outcome unknown; they are not undone (see KNOWN_ISSUES.md).
    const tl::Updates updates = call_rpc(req);

    // From here Telegram has accepted the join. Any failure below must undo it with phone.leaveGroupCall, then throw the
    // original error. If the undo also fails, the original error still propagates, and the call stays recorded as
    // joined so a retry is refused until leave_group_call(call, source) succeeds.
    const auto undo_accepted_join = [&](const char* why) {
        try {
            leave_group_call(call, request.source);
        } catch (...) {
            joined_group_call_ = call;
        }
        throw errors::Error(errors::Category::Serialization, why);
    };

    std::vector<std::shared_ptr<tl::Update>> single; // storage for the updateShort form
    const std::vector<std::shared_ptr<tl::Update>>* list = nullptr;
    if (const auto* u = std::get_if<ty::updates>(&updates.value)) {
        cache_users_chats(u->users, u->chats);
        list = &u->updates;
    } else if (const auto* c = std::get_if<ty::updatesCombined>(&updates.value)) {
        cache_users_chats(c->users, c->chats);
        list = &c->updates;
    } else if (const auto* s = std::get_if<ty::updateShort>(&updates.value)) {
        single.push_back(s->update);
        list = &single;
    }
    if (list == nullptr)
        undo_accepted_join("phone.joinGroupCall returned an Updates variant with no update list");

    std::vector<const ty::updateGroupCallConnection*> connections;
    for (const auto& up : *list) {
        if (!up)
            continue;
        if (const auto* cn = std::get_if<ty::updateGroupCallConnection>(&up->value))
            connections.push_back(cn);
    }
    if (connections.empty())
        undo_accepted_join("phone.joinGroupCall returned no updateGroupCallConnection");
    if (connections.size() > 1)
        undo_accepted_join("phone.joinGroupCall returned two connections");
    const ty::updateGroupCallConnection& conn = *connections.front();
    std::string connection_json = json_string(conn.params);
    if (connection_json.empty())
        undo_accepted_join("updateGroupCallConnection has no usable params");
    const GroupCallJoinResult out { std::move(connection_json), conn.presentation };

    joined_group_call_ = call;
    // Group-call updates in the same response reach event handlers like any other update. Other kinds are not dispatched
    // here: their pts ordering belongs to the normal update path.
    for (const auto& up : *list) {
        if (!up)
            continue;
        const bool group_update = std::holds_alternative<ty::updateGroupCallParticipants>(up->value)
            || std::holds_alternative<ty::updateGroupCall>(up->value)
            || std::holds_alternative<ty::updateGroupCallConnection>(up->value);
        if (group_update)
            dispatch_update_unchecked(*up);
    }
    return out;
}

void Client::leave_group_call(const GroupCallRef& call, std::int32_t source) {
    require_session();
    fn::phone_leaveGroupCall req;
    req.call = std::make_shared<tl::InputGroupCall>(input_call(call));
    req.source = source;
    const tl::Updates updates = call_rpc(req);
    const std::vector<std::shared_ptr<tl::Update>>* list = nullptr;
    std::vector<std::shared_ptr<tl::Update>> single;
    if (const auto* u = std::get_if<ty::updates>(&updates.value)) {
        cache_users_chats(u->users, u->chats);
        list = &u->updates;
    } else if (const auto* c = std::get_if<ty::updatesCombined>(&updates.value)) {
        cache_users_chats(c->users, c->chats);
        list = &c->updates;
    } else if (const auto* s = std::get_if<ty::updateShort>(&updates.value)) {
        single.push_back(s->update);
        list = &single;
    }
    if (list != nullptr) {
        for (const auto& up : *list) {
            if (!up)
                continue;
            const bool group_update = std::holds_alternative<ty::updateGroupCallParticipants>(up->value)
                || std::holds_alternative<ty::updateGroupCall>(up->value)
                || std::holds_alternative<ty::updateGroupCallConnection>(up->value);
            if (group_update)
                dispatch_update_unchecked(*up);
        }
    }
    if (joined_group_call_ && joined_group_call_->id == call.id)
        joined_group_call_.reset();
}

void Client::on_group_call_event(GroupCallEventHandler handler) {
    auto tracker = std::make_shared<GroupCallTracker>();
    on_raw_update([tracker, handler = std::move(handler)](Client& c, const tl::Update& up) {
        if (const auto* gp = std::get_if<ty::updateGroupCallParticipants>(&up.value)) {
            if (!gp->call)
                return;
            const auto ref = ref_of(*gp->call);
            if (!ref)
                return;
            {
                std::lock_guard<std::mutex> lock(tracker->mu);
                const auto it = tracker->participants_version.find(ref->id);
                if (it != tracker->participants_version.end() && gp->version <= it->second)
                    return; // stale or duplicate
                tracker->participants_version[ref->id] = gp->version;
            }
            GroupCallEvent ev;
            ev.kind = GroupCallEventKind::ParticipantsUpdated;
            ev.call = *ref;
            ev.version = gp->version;
            for (const auto& p : gp->participants) {
                if (!p)
                    continue;
                if (const auto* gpart = std::get_if<ty::groupCallParticipant>(&p->value)) {
                    if (!gpart->peer)
                        continue;
                    ev.participants.push_back(participant_info(*gpart, c.cache_));
                }
            }
            handler(c, ev);
        } else if (const auto* gc = std::get_if<ty::updateGroupCall>(&up.value)) {
            if (!gc->call)
                return;
            if (const auto* d = std::get_if<ty::groupCallDiscarded>(&gc->call->value)) {
                {
                    std::lock_guard<std::mutex> lock(tracker->mu);
                    tracker->call_version.erase(d->id);
                    tracker->participants_version.erase(d->id);
                }
                GroupCallEvent ev;
                ev.kind = GroupCallEventKind::CallDiscarded;
                ev.call = GroupCallRef { d->id, d->access_hash };
                handler(c, ev);
                return;
            }
            const auto* g = std::get_if<ty::groupCall>(&gc->call->value);
            if (g == nullptr)
                return;
            {
                std::lock_guard<std::mutex> lock(tracker->mu);
                const auto it = tracker->call_version.find(g->id);
                if (it != tracker->call_version.end() && g->version <= it->second)
                    return; // stale or duplicate
                tracker->call_version[g->id] = g->version;
            }
            GroupCallEvent ev;
            ev.kind = GroupCallEventKind::CallUpdated;
            ev.info = info_of(*g);
            ev.call = ev.info->ref;
            ev.version = g->version;
            handler(c, ev);
        } else if (const auto* cn = std::get_if<ty::updateGroupCallConnection>(&up.value)) {
            GroupCallEvent ev;
            ev.kind = GroupCallEventKind::ConnectionUpdated;
            ev.connection_params = json_string(cn->params);
            ev.connection_presentation = cn->presentation;
            handler(c, ev);
        }
    });
}

} // namespace cppgram
