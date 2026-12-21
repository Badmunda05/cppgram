// Group call signaling against a scripted fake DC: request bytes, typed results, event delivery rules, and the
// GroupCallSession join/leave order with a mock voice engine. Offline only. No live Telegram account is used.
#include <gtest/gtest.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "cppgram/client.h"
#include "cppgram/errors.h"
#include "cppgram/group_call.h"
#include "cppgram/mtproto/schema/api.h"
#include "fake_dc.h"

using cppgram::Client;
using cppgram::ClientOptions;
using cppgram::GroupCallEvent;
using cppgram::GroupCallEventKind;
using cppgram::GroupCallJoinRequest;
using cppgram::GroupCallRef;
using cppgram::GroupCallSession;
using cppgram::GroupCallVoiceEngine;
using cppgram::PeerKind;
using cppgram::PeerRef;
using cppgram::mtproto::Bytes;
using cppgram::mtproto::TlReader;
using cppgram::mtproto::TlWriter;
using cppgram::testing::FakeDc;
namespace fn = cppgram::mtproto::tl::functions;
namespace ty = cppgram::mtproto::tl::types;
namespace tl = cppgram::mtproto::tl;

namespace {

constexpr std::int64_t kCallId = 777001;
constexpr std::int64_t kCallHash = 4242;
constexpr std::int64_t kChannelId = 1001;
constexpr std::int64_t kChannelHash = 555;
constexpr std::uint32_t kRpcErrorId = 0x2144ca19u; // rpc_error: error_code int, error_message string
const std::string kParams = R"({"ufrag":"u1","pwd":"p1","ssrc":4321})";
const std::string kServerParams = R"({"transport":{"ufrag":"srv","pwd":"srvpwd"}})";

std::string temp_dir_name(const char* tag) {
    static std::atomic<int> counter { 0 };
    auto dir = std::filesystem::temp_directory_path()
        / ("cppgram-groupcall-" + std::string(tag) + "-" + std::to_string(::getpid()) + "-"
           + std::to_string(counter++));
    std::filesystem::create_directories(dir);
    return dir.string();
}

ClientOptions options_for(FakeDc& dc, const std::string& session) {
    ClientOptions o;
    o.api_id = 4242;
    o.api_hash = "00000000000000000000000000000000"; // dummy test value
    o.dc_ip = "127.0.0.1";
    o.dc_port = dc.port();
    o.dc_id = 2;
    o.server_keys = { dc.public_key() };
    o.session_path = session;
    o.connect_timeout_ms = 2000;
    o.verify_cdn_hashes = true;
    return o;
}

PeerRef channel_peer() {
    return PeerRef { PeerKind::Channel, kChannelId, kChannelHash, true };
}
// join_as needs an access hash for a user peer. resolve("me") supplies one in real use.
PeerRef self_peer() {
    return PeerRef { PeerKind::User, 99, 1234, true };
}
GroupCallRef call_ref() {
    return GroupCallRef { kCallId, kCallHash };
}

std::shared_ptr<tl::InputGroupCall> input_call() {
    return std::make_shared<tl::InputGroupCall>(tl::InputGroupCall { ty::inputGroupCall { kCallId, kCallHash } });
}

std::shared_ptr<tl::Update> participants_update(std::int32_t version, std::int64_t user_id) {
    ty::groupCallParticipant p;
    p.peer = std::make_shared<tl::Peer>(tl::Peer { ty::peerUser { user_id } });
    p.date = 1700000000;
    p.source = 1234;
    ty::updateGroupCallParticipants u;
    u.call = input_call();
    u.participants.push_back(std::make_shared<tl::GroupCallParticipant>(tl::GroupCallParticipant { p }));
    u.version = version;
    return std::make_shared<tl::Update>(tl::Update { u });
}

std::shared_ptr<tl::Update> call_update(std::int32_t version) {
    ty::groupCall g;
    g.id = kCallId;
    g.access_hash = kCallHash;
    g.version = version;
    g.participants_count = 3;
    g.title = "Test call";
    ty::updateGroupCall u;
    u.call = std::make_shared<tl::GroupCall>(tl::GroupCall { g });
    return std::make_shared<tl::Update>(tl::Update { u });
}

std::shared_ptr<tl::Update> discarded_update() {
    ty::groupCallDiscarded d;
    d.id = kCallId;
    d.access_hash = kCallHash;
    d.duration = 30;
    ty::updateGroupCall u;
    u.call = std::make_shared<tl::GroupCall>(tl::GroupCall { d });
    return std::make_shared<tl::Update>(tl::Update { u });
}

std::shared_ptr<tl::Update> connection_update(const std::string& params) {
    ty::updateGroupCallConnection c;
    c.params = std::make_shared<tl::DataJSON>(tl::DataJSON { ty::dataJSON { params } });
    return std::make_shared<tl::Update>(tl::Update { c });
}

void write_updates(TlWriter& out, std::vector<std::shared_ptr<tl::Update>> list) {
    ty::updates u;
    u.updates = std::move(list);
    u.date = 1700000000;
    u.seq = 0;
    u.serialize(out);
}

void write_rpc_error(TlWriter& out, std::int32_t code, const std::string& message) {
    out.write_uint32(kRpcErrorId);
    out.write_int32(code);
    out.write_string(message);
}

// Request bodies, captured by the fake DC. The handler sees the bytes after the method id.
struct Seen {
    std::mutex mu;
    std::vector<std::uint32_t> methods;
    std::vector<Bytes> bodies;

    void record(std::uint32_t id, const Bytes& body) {
        std::lock_guard<std::mutex> lock(mu);
        methods.push_back(id);
        bodies.push_back(body);
    }
    int count(std::uint32_t id) {
        std::lock_guard<std::mutex> lock(mu);
        return static_cast<int>(std::count(methods.begin(), methods.end(), id));
    }
    Bytes last_body(std::uint32_t id) {
        std::lock_guard<std::mutex> lock(mu);
        for (std::size_t i = methods.size(); i-- > 0;) {
            if (methods[i] == id)
                return bodies[i];
        }
        return {};
    }
};

bool contains(const Bytes& haystack, const std::string& needle) {
    return std::search(haystack.begin(), haystack.end(), needle.begin(), needle.end()) != haystack.end();
}

// Reads the int32 at the end of a request body. phone.leaveGroupCall ends with `source`.
std::int32_t trailing_int32(const Bytes& body) {
    if (body.size() < 4)
        return -1;
    const std::size_t p = body.size() - 4;
    return static_cast<std::int32_t>(
        static_cast<std::uint32_t>(body[p]) | (static_cast<std::uint32_t>(body[p + 1]) << 8)
        | (static_cast<std::uint32_t>(body[p + 2]) << 16) | (static_cast<std::uint32_t>(body[p + 3]) << 24));
}

// Voice engine double. Records what the session asked of it.
class MockEngine : public GroupCallVoiceEngine {
public:
    std::string payload = kParams;
    std::int32_t source = 4321;
    bool apply_throws = false;
    std::string applied;
    int stops = 0;

    std::string join_payload() override {
        return payload;
    }
    std::int32_t audio_source() const override {
        return source;
    }
    void apply_connection(std::string_view params_json) override {
        if (apply_throws)
            throw std::runtime_error("engine rejected the connection");
        applied = std::string(params_json);
    }
    void stop() noexcept override {
        ++stops;
    }
};

} // namespace

// ---- lookup and info ------------------------------------------------------------------------------------------------

TEST(GroupCallFakeDc, FindGroupCallReturnsTheChannelsActiveCallOrNothing) {
    FakeDc dc;
    const std::string dir = temp_dir_name("find");
    std::atomic<bool> has_call { true };
    dc.set_handler([&](std::uint32_t id, TlReader&, TlWriter& out) {
        if (id != fn::channels_getFullChannel::kId)
            return false;
        ty::channelFull cf;
        cf.id = kChannelId;
        cf.about = "about";
        cf.chat_photo = std::make_shared<tl::Photo>(tl::Photo { ty::photoEmpty { 1 } });
        cf.notify_settings
            = std::make_shared<tl::PeerNotifySettings>(tl::PeerNotifySettings { ty::peerNotifySettings {} });
        if (has_call)
            cf.call = input_call();
        ty::messages_chatFull full;
        full.full_chat = std::make_shared<tl::ChatFull>(tl::ChatFull { cf });
        full.serialize(out);
        return true;
    });
    Client client(options_for(dc, (std::filesystem::path(dir) / "s.session").string()));
    client.connect();
    const auto found = client.find_group_call(channel_peer());
    has_call = false;
    const auto none = client.find_group_call(channel_peer());
    client.disconnect();

    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(found->id, kCallId);
    EXPECT_EQ(found->access_hash, kCallHash);
    EXPECT_FALSE(none.has_value());
}

TEST(GroupCallFakeDc, GetGroupCallReturnsTheCallInfo) {
    FakeDc dc;
    const std::string dir = temp_dir_name("get");
    dc.set_handler([](std::uint32_t id, TlReader&, TlWriter& out) {
        if (id != fn::phone_getGroupCall::kId)
            return false;
        ty::groupCall g;
        g.id = kCallId;
        g.access_hash = kCallHash;
        g.version = 9;
        g.participants_count = 5;
        g.creator = true;
        g.join_muted = true;
        g.title = "Music";
        ty::phone_groupCall res;
        res.call = std::make_shared<tl::GroupCall>(tl::GroupCall { g });
        res.serialize(out);
        return true;
    });
    Client client(options_for(dc, (std::filesystem::path(dir) / "s.session").string()));
    client.connect();
    const auto info = client.get_group_call(call_ref());
    client.disconnect();

    EXPECT_EQ(info.ref.id, kCallId);
    EXPECT_EQ(info.version, 9);
    EXPECT_EQ(info.participants_count, 5);
    EXPECT_EQ(info.title, "Music");
    EXPECT_TRUE(info.creator);
    EXPECT_TRUE(info.join_muted);
}

// ---- join and leave ---------------------------------------------------------------------------------------------------

TEST(GroupCallFakeDc, JoinSendsThePayloadAndReturnsTheServerConnection) {
    FakeDc dc;
    const std::string dir = temp_dir_name("join");
    Seen seen;
    dc.set_handler([&](std::uint32_t id, TlReader& args, TlWriter& out) {
        if (id != fn::phone_joinGroupCall::kId)
            return false;
        seen.record(id, args.read_raw(args.remaining()));
        write_updates(out, { connection_update(kServerParams) });
        return true;
    });
    Client client(options_for(dc, (std::filesystem::path(dir) / "s.session").string()));
    client.connect();
    GroupCallJoinRequest req;
    req.join_as = self_peer();
    req.params_json = kParams;
    const auto result = client.join_group_call(call_ref(), req);
    client.disconnect();

    EXPECT_EQ(result.params_json, kServerParams);
    EXPECT_FALSE(result.presentation);
    EXPECT_TRUE(contains(seen.last_body(fn::phone_joinGroupCall::kId), kParams));
}

// Join failure paths. An RPC error means Telegram rejected the join: no leave is sent. An Updates response means the
// join was accepted, so an invalid or missing connection is undone with phone.leaveGroupCall(source) before the error
// is thrown. Source 4321 is the audio ssrc declared by kParams and is passed through as request.source.
namespace {

// Serves phone.joinGroupCall with `join` and phone.leaveGroupCall with `leave`. Each responder writes the response and
// every request is recorded in `seen`.
using Responder = std::function<void(TlWriter&)>;

FakeDc::Handler join_leave_handler(Seen& seen, Responder join, Responder leave) {
    return [&seen, join, leave](std::uint32_t id, TlReader& args, TlWriter& out) {
        if (id == fn::phone_joinGroupCall::kId) {
            seen.record(id, args.read_raw(args.remaining()));
            join(out);
            return true;
        }
        if (id == fn::phone_leaveGroupCall::kId) {
            seen.record(id, args.read_raw(args.remaining()));
            leave(out);
            return true;
        }
        return false;
    };
}

GroupCallJoinRequest join_request(std::int32_t source = 4321) {
    GroupCallJoinRequest req;
    req.join_as = self_peer();
    req.params_json = kParams;
    req.source = source;
    return req;
}

} // namespace

TEST(GroupCallFakeDc, NormalJoinSendsNoLeave) {
    FakeDc dc;
    const std::string dir = temp_dir_name("join-ok");
    Seen seen;
    dc.set_handler(join_leave_handler(
        seen,
        [](TlWriter& out) {
            write_updates(out, { connection_update(kServerParams) });
        },
        [](TlWriter& out) {
            write_updates(out, {});
        }));
    Client client(options_for(dc, (std::filesystem::path(dir) / "s.session").string()));
    client.connect();
    const auto result = client.join_group_call(call_ref(), join_request());
    client.disconnect();

    EXPECT_EQ(result.params_json, kServerParams);
    EXPECT_EQ(seen.count(fn::phone_joinGroupCall::kId), 1);
    EXPECT_EQ(seen.count(fn::phone_leaveGroupCall::kId), 0);
}

TEST(GroupCallFakeDc, ExplicitJoinRejectionSendsNoLeaveAndRecordsNoJoin) {
    FakeDc dc;
    const std::string dir = temp_dir_name("join-rejected");
    Seen seen;
    std::atomic<bool> accept { false };
    dc.set_handler(join_leave_handler(
        seen,
        [&](TlWriter& out) {
            if (accept)
                write_updates(out, { connection_update(kServerParams) });
            else
                write_rpc_error(out, 400, "GROUPCALL_FORBIDDEN");
        },
        [](TlWriter& out) {
            write_updates(out, {});
        }));
    Client client(options_for(dc, (std::filesystem::path(dir) / "s.session").string()));
    client.connect();
    EXPECT_THROW(client.join_group_call(call_ref(), join_request()), cppgram::mtproto::RpcError);
    EXPECT_EQ(seen.count(fn::phone_leaveGroupCall::kId), 0) << "a rejected join must not be followed by a leave";

    // Not recorded as joined, so the next join is sent.
    accept = true;
    const auto ok = client.join_group_call(call_ref(), join_request());
    client.disconnect();
    EXPECT_EQ(ok.params_json, kServerParams);
    EXPECT_EQ(seen.count(fn::phone_joinGroupCall::kId), 2);
    EXPECT_EQ(seen.count(fn::phone_leaveGroupCall::kId), 0);
}

TEST(GroupCallFakeDc, AcceptedJoinWithoutConnectionIsUndoneWithLeaveThenFails) {
    FakeDc dc;
    const std::string dir = temp_dir_name("join-noconn");
    Seen seen;
    std::atomic<bool> send_connection { false };
    dc.set_handler(join_leave_handler(
        seen,
        [&](TlWriter& out) {
            if (send_connection)
                write_updates(out, { connection_update(kServerParams) });
            else
                write_updates(out, { participants_update(1, 7) });
        },
        [](TlWriter& out) {
            write_updates(out, {});
        }));
    Client client(options_for(dc, (std::filesystem::path(dir) / "s.session").string()));
    client.connect();
    try {
        client.join_group_call(call_ref(), join_request());
        ADD_FAILURE() << "join without updateGroupCallConnection must throw";
    } catch (const cppgram::errors::Error& e) {
        EXPECT_EQ(e.category(), cppgram::errors::Category::Serialization);
        EXPECT_NE(std::string(e.what()).find("no updateGroupCallConnection"), std::string::npos) << e.what();
    }
    EXPECT_EQ(seen.count(fn::phone_leaveGroupCall::kId), 1) << "the accepted join must be undone once";
    EXPECT_EQ(trailing_int32(seen.last_body(fn::phone_leaveGroupCall::kId)), 4321);

    // The undo succeeded, so the call is not recorded as joined and a new join is sent.
    send_connection = true;
    const auto ok = client.join_group_call(call_ref(), join_request());
    client.disconnect();
    EXPECT_EQ(ok.params_json, kServerParams);
    EXPECT_EQ(seen.count(fn::phone_joinGroupCall::kId), 2);
    EXPECT_EQ(seen.count(fn::phone_leaveGroupCall::kId), 1);
}

TEST(GroupCallFakeDc, AcceptedJoinWithMalformedConnectionIsUndone) {
    FakeDc dc;
    const std::string dir = temp_dir_name("join-malformed");
    Seen seen;
    dc.set_handler(join_leave_handler(
        seen,
        [](TlWriter& out) {
            write_updates(out, { connection_update("") });
        },
        [](TlWriter& out) {
            write_updates(out, {});
        }));
    Client client(options_for(dc, (std::filesystem::path(dir) / "s.session").string()));
    client.connect();
    EXPECT_THROW(client.join_group_call(call_ref(), join_request()), cppgram::errors::Error);
    client.disconnect();
    EXPECT_EQ(seen.count(fn::phone_leaveGroupCall::kId), 1);
    EXPECT_EQ(trailing_int32(seen.last_body(fn::phone_leaveGroupCall::kId)), 4321);
}

TEST(GroupCallFakeDc, AcceptedJoinWithTwoConnectionsIsUndoneOnce) {
    FakeDc dc;
    const std::string dir = temp_dir_name("join-two");
    Seen seen;
    dc.set_handler(join_leave_handler(
        seen,
        [](TlWriter& out) {
            write_updates(out, { connection_update(kServerParams), connection_update(kServerParams) });
        },
        [](TlWriter& out) {
            write_updates(out, {});
        }));
    Client client(options_for(dc, (std::filesystem::path(dir) / "s.session").string()));
    client.connect();
    EXPECT_THROW(client.join_group_call(call_ref(), join_request()), cppgram::errors::Error);
    client.disconnect();
    EXPECT_EQ(seen.count(fn::phone_leaveGroupCall::kId), 1) << "one undo, not one per connection";
}

TEST(GroupCallFakeDc, FailedUndoKeepsTheOriginalErrorAndTheJoinRecorded) {
    FakeDc dc;
    const std::string dir = temp_dir_name("join-undo-fails");
    Seen seen;
    std::atomic<bool> leave_ok { false };
    dc.set_handler(join_leave_handler(
        seen,
        [](TlWriter& out) {
            write_updates(out, { participants_update(1, 7) });
        },
        [&](TlWriter& out) {
            if (leave_ok)
                write_updates(out, {});
            else
                write_rpc_error(out, 500, "INTERNAL");
        }));
    Client client(options_for(dc, (std::filesystem::path(dir) / "s.session").string()));
    client.connect();
    try {
        client.join_group_call(call_ref(), join_request());
        ADD_FAILURE() << "the original join error must propagate";
    } catch (const cppgram::errors::Error& e) {
        // The original error, not the cleanup's RPC error.
        EXPECT_EQ(e.category(), cppgram::errors::Category::Serialization);
        EXPECT_NE(std::string(e.what()).find("no updateGroupCallConnection"), std::string::npos) << e.what();
    }
    EXPECT_EQ(seen.count(fn::phone_leaveGroupCall::kId), 1);

    // Telegram may still hold the account in the call, so a new join is refused locally until a leave succeeds.
    EXPECT_THROW(client.join_group_call(call_ref(), join_request()), std::logic_error);
    EXPECT_EQ(seen.count(fn::phone_joinGroupCall::kId), 1);

    leave_ok = true;
    client.leave_group_call(call_ref(), 4321);
    client.disconnect();
    EXPECT_EQ(seen.count(fn::phone_leaveGroupCall::kId), 2);
}

TEST(GroupCallSessionFakeDc, InvalidAcceptedJoinUndoesOnceAndLeaveIsNoOp) {
    FakeDc dc;
    const std::string dir = temp_dir_name("session-invalid");
    Seen seen;
    dc.set_handler(join_leave_handler(
        seen,
        [](TlWriter& out) {
            write_updates(out, { participants_update(1, 7) });
        },
        [](TlWriter& out) {
            write_updates(out, {});
        }));
    Client client(options_for(dc, (std::filesystem::path(dir) / "s.session").string()));
    client.connect();
    MockEngine engine;
    GroupCallSession session(client, call_ref(), engine);
    EXPECT_THROW(session.join(self_peer()), cppgram::errors::Error);
    EXPECT_EQ(session.state(), cppgram::GroupCallState::Idle);
    EXPECT_EQ(engine.stops, 1);

    session.leave(); // Idle: no request
    client.disconnect();
    EXPECT_EQ(seen.count(fn::phone_leaveGroupCall::kId), 1) << "the session must not send a second leave";
    EXPECT_EQ(engine.stops, 1);
}

TEST(GroupCallFakeDc, RejectedJoinFromASessionSendsNoLeave) {
    FakeDc dc;
    const std::string dir = temp_dir_name("session-rejected");
    Seen seen;
    dc.set_handler(join_leave_handler(
        seen,
        [](TlWriter& out) {
            write_rpc_error(out, 400, "GROUPCALL_FORBIDDEN");
        },
        [](TlWriter& out) {
            write_updates(out, {});
        }));
    Client client(options_for(dc, (std::filesystem::path(dir) / "s.session").string()));
    client.connect();
    MockEngine engine;
    GroupCallSession session(client, call_ref(), engine);
    EXPECT_THROW(session.join(self_peer()), cppgram::mtproto::RpcError);
    client.disconnect();
    EXPECT_EQ(session.state(), cppgram::GroupCallState::Idle);
    EXPECT_EQ(engine.stops, 1);
    EXPECT_EQ(seen.count(fn::phone_leaveGroupCall::kId), 0);
}

TEST(GroupCallFakeDc, SecondJoinWhileJoinedIsRejectedLocallyUntilLeave) {
    FakeDc dc;
    const std::string dir = temp_dir_name("twice");
    Seen seen;
    dc.set_handler([&](std::uint32_t id, TlReader& args, TlWriter& out) {
        if (id == fn::phone_joinGroupCall::kId) {
            seen.record(id, args.read_raw(args.remaining()));
            write_updates(out, { connection_update(kServerParams) });
            return true;
        }
        if (id == fn::phone_leaveGroupCall::kId) {
            seen.record(id, args.read_raw(args.remaining()));
            write_updates(out, {});
            return true;
        }
        return false;
    });
    Client client(options_for(dc, (std::filesystem::path(dir) / "s.session").string()));
    client.connect();
    GroupCallJoinRequest req;
    req.join_as = self_peer();
    req.params_json = kParams;
    client.join_group_call(call_ref(), req);
    EXPECT_THROW(client.join_group_call(call_ref(), req), std::logic_error);
    EXPECT_EQ(seen.count(fn::phone_joinGroupCall::kId), 1) << "the rejected second join must not reach the server";

    client.leave_group_call(call_ref(), 4321);
    client.join_group_call(call_ref(), req); // allowed again after leave
    client.leave_group_call(call_ref(), 4321);
    client.disconnect();
    EXPECT_EQ(seen.count(fn::phone_joinGroupCall::kId), 2);
    EXPECT_EQ(seen.count(fn::phone_leaveGroupCall::kId), 2);
}

TEST(GroupCallFakeDc, LeaveSendsTheDeclaredSource) {
    FakeDc dc;
    const std::string dir = temp_dir_name("leave");
    Seen seen;
    dc.set_handler([&](std::uint32_t id, TlReader& args, TlWriter& out) {
        if (id != fn::phone_leaveGroupCall::kId)
            return false;
        seen.record(id, args.read_raw(args.remaining()));
        write_updates(out, {});
        return true;
    });
    Client client(options_for(dc, (std::filesystem::path(dir) / "s.session").string()));
    client.connect();
    client.leave_group_call(call_ref(), 98765);
    client.disconnect();
    EXPECT_EQ(trailing_int32(seen.last_body(fn::phone_leaveGroupCall::kId)), 98765);
}

// ---- events -----------------------------------------------------------------------------------------------------------

TEST(GroupCallFakeDc, ParticipantUpdatesAreDeliveredOncePerNewerVersion) {
    FakeDc dc;
    const std::string dir = temp_dir_name("participants");
    dc.set_handler([](std::uint32_t id, TlReader&, TlWriter& out) {
        if (id != fn::phone_joinGroupCall::kId)
            return false;
        write_updates(out,
                      { participants_update(5, 10), // delivered
                        participants_update(5, 11), // same version: duplicate, dropped
                        participants_update(4, 12), // older version: stale, dropped
                        participants_update(6, 13), // newer: delivered
                        connection_update(kServerParams) });
        return true;
    });
    Client client(options_for(dc, (std::filesystem::path(dir) / "s.session").string()));
    std::vector<GroupCallEvent> events;
    client.on_group_call_event([&](Client&, const GroupCallEvent& e) {
        events.push_back(e);
    });
    client.connect();
    GroupCallJoinRequest req;
    req.join_as = self_peer();
    req.params_json = kParams;
    client.join_group_call(call_ref(), req);
    client.disconnect();

    ASSERT_EQ(events.size(), 3u);
    EXPECT_EQ(events[0].kind, GroupCallEventKind::ParticipantsUpdated);
    EXPECT_EQ(events[0].version, 5);
    ASSERT_EQ(events[0].participants.size(), 1u);
    EXPECT_EQ(events[0].participants[0].peer.id, 10);
    EXPECT_EQ(events[1].kind, GroupCallEventKind::ParticipantsUpdated);
    EXPECT_EQ(events[1].version, 6);
    EXPECT_EQ(events[1].participants[0].peer.id, 13);
    EXPECT_EQ(events[2].kind, GroupCallEventKind::ConnectionUpdated);
    ASSERT_TRUE(events[2].connection_params.has_value());
    EXPECT_EQ(*events[2].connection_params, kServerParams);
}

TEST(GroupCallFakeDc, CallUpdatesAndDiscardArriveAsTypedEvents) {
    FakeDc dc;
    const std::string dir = temp_dir_name("callevents");
    dc.set_handler([](std::uint32_t id, TlReader&, TlWriter& out) {
        if (id != fn::phone_leaveGroupCall::kId)
            return false;
        write_updates(out, { call_update(3), call_update(3), call_update(2), discarded_update() });
        return true;
    });
    Client client(options_for(dc, (std::filesystem::path(dir) / "s.session").string()));
    std::vector<GroupCallEvent> events;
    client.on_group_call_event([&](Client&, const GroupCallEvent& e) {
        events.push_back(e);
    });
    client.connect();
    client.leave_group_call(call_ref(), 1);
    client.disconnect();

    ASSERT_EQ(events.size(), 2u);
    EXPECT_EQ(events[0].kind, GroupCallEventKind::CallUpdated);
    ASSERT_TRUE(events[0].info.has_value());
    EXPECT_EQ(events[0].info->version, 3);
    EXPECT_EQ(events[0].info->title, "Test call");
    EXPECT_EQ(events[0].call.id, kCallId);
    EXPECT_EQ(events[1].kind, GroupCallEventKind::CallDiscarded);
    EXPECT_EQ(events[1].call.id, kCallId);
}

// ---- session -----------------------------------------------------------------------------------------------------------

TEST(GroupCallSessionFakeDc, JoinThenLeaveFollowsTheEngineContract) {
    FakeDc dc;
    const std::string dir = temp_dir_name("session-ok");
    Seen seen;
    dc.set_handler([&](std::uint32_t id, TlReader& args, TlWriter& out) {
        if (id == fn::phone_joinGroupCall::kId) {
            seen.record(id, args.read_raw(args.remaining()));
            write_updates(out, { connection_update(kServerParams) });
            return true;
        }
        if (id == fn::phone_leaveGroupCall::kId) {
            seen.record(id, args.read_raw(args.remaining()));
            write_updates(out, {});
            return true;
        }
        return false;
    });
    Client client(options_for(dc, (std::filesystem::path(dir) / "s.session").string()));
    client.connect();
    MockEngine engine;
    {
        GroupCallSession session(client, call_ref(), engine);
        EXPECT_EQ(session.state(), cppgram::GroupCallState::Idle);
        session.join(self_peer());
        EXPECT_TRUE(session.joined());
        EXPECT_EQ(engine.applied, kServerParams);
        EXPECT_TRUE(contains(seen.last_body(fn::phone_joinGroupCall::kId), kParams));

        session.leave();
        EXPECT_FALSE(session.joined());
        EXPECT_EQ(engine.stops, 1);
        EXPECT_EQ(trailing_int32(seen.last_body(fn::phone_leaveGroupCall::kId)), 4321);
        session.leave(); // no-op when not joined
        EXPECT_EQ(engine.stops, 1);
    }
    client.disconnect();
    EXPECT_EQ(engine.stops, 1);
}

TEST(GroupCallSessionFakeDc, FailedJoinStopsTheEngineAndStaysIdle) {
    FakeDc dc;
    const std::string dir = temp_dir_name("session-fail");
    Seen seen;
    dc.set_handler([&](std::uint32_t id, TlReader& args, TlWriter& out) {
        if (id == fn::phone_joinGroupCall::kId) {
            seen.record(id, args.read_raw(args.remaining()));
            write_rpc_error(out, 400, "GROUPCALL_JOIN_MISSING");
            return true;
        }
        return false;
    });
    Client client(options_for(dc, (std::filesystem::path(dir) / "s.session").string()));
    client.connect();
    MockEngine engine;
    GroupCallSession session(client, call_ref(), engine);
    EXPECT_THROW(session.join(self_peer()), cppgram::mtproto::RpcError);
    client.disconnect();

    EXPECT_EQ(session.state(), cppgram::GroupCallState::Idle);
    EXPECT_TRUE(engine.applied.empty());
    EXPECT_EQ(engine.stops, 1);
    EXPECT_EQ(seen.count(fn::phone_leaveGroupCall::kId), 0) << "nothing joined, so nothing to undo";
}

TEST(GroupCallSessionFakeDc, EngineRejectionAfterAJoinUndoesTheServerSideJoin) {
    FakeDc dc;
    const std::string dir = temp_dir_name("session-reject");
    Seen seen;
    dc.set_handler([&](std::uint32_t id, TlReader& args, TlWriter& out) {
        if (id == fn::phone_joinGroupCall::kId) {
            seen.record(id, args.read_raw(args.remaining()));
            write_updates(out, { connection_update(kServerParams) });
            return true;
        }
        if (id == fn::phone_leaveGroupCall::kId) {
            seen.record(id, args.read_raw(args.remaining()));
            write_updates(out, {});
            return true;
        }
        return false;
    });
    Client client(options_for(dc, (std::filesystem::path(dir) / "s.session").string()));
    client.connect();
    MockEngine engine;
    engine.apply_throws = true;
    GroupCallSession session(client, call_ref(), engine);
    try {
        session.join(self_peer());
        ADD_FAILURE() << "the engine's rejection must be rethrown";
    } catch (const std::runtime_error& e) {
        EXPECT_EQ(std::string(e.what()), "engine rejected the connection");
    }
    client.disconnect();

    EXPECT_EQ(session.state(), cppgram::GroupCallState::Idle);
    EXPECT_EQ(engine.stops, 1);
    EXPECT_EQ(seen.count(fn::phone_leaveGroupCall::kId), 1);
    EXPECT_EQ(trailing_int32(seen.last_body(fn::phone_leaveGroupCall::kId)), 4321);
}

TEST(GroupCallSessionFakeDc, FailedLeaveKeepsTheSessionJoinedSoItCanRetry) {
    FakeDc dc;
    const std::string dir = temp_dir_name("session-retry");
    std::atomic<int> leave_calls { 0 };
    dc.set_handler([&](std::uint32_t id, TlReader&, TlWriter& out) {
        if (id == fn::phone_joinGroupCall::kId) {
            write_updates(out, { connection_update(kServerParams) });
            return true;
        }
        if (id == fn::phone_leaveGroupCall::kId) {
            if (leave_calls++ == 0) {
                write_rpc_error(out, 500, "INTERNAL");
            } else {
                write_updates(out, {});
            }
            return true;
        }
        return false;
    });
    Client client(options_for(dc, (std::filesystem::path(dir) / "s.session").string()));
    client.connect();
    MockEngine engine;
    GroupCallSession session(client, call_ref(), engine);
    session.join(self_peer());
    EXPECT_ANY_THROW(session.leave());
    EXPECT_TRUE(session.joined());
    EXPECT_EQ(engine.stops, 1);
    session.leave(); // retry succeeds
    EXPECT_FALSE(session.joined());
    client.disconnect();
    EXPECT_EQ(leave_calls.load(), 2);
}

TEST(GroupCallSessionFakeDc, DestroyingAJoinedSessionStopsTheEngineWithoutSendingLeave) {
    FakeDc dc;
    const std::string dir = temp_dir_name("session-dtor");
    Seen seen;
    dc.set_handler([&](std::uint32_t id, TlReader& args, TlWriter& out) {
        if (id == fn::phone_joinGroupCall::kId) {
            seen.record(id, args.read_raw(args.remaining()));
            write_updates(out, { connection_update(kServerParams) });
            return true;
        }
        return false;
    });
    Client client(options_for(dc, (std::filesystem::path(dir) / "s.session").string()));
    client.connect();
    MockEngine engine;
    {
        GroupCallSession session(client, call_ref(), engine);
        session.join(self_peer());
    }
    client.disconnect();
    EXPECT_EQ(engine.stops, 1);
    EXPECT_EQ(seen.count(fn::phone_leaveGroupCall::kId), 0);
}
