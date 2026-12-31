// SPDX-License-Identifier: MIT
#pragma once
#include <cppgram/client.h>
#include <iostream>
#include <optional>
#include <string>

namespace voice_example {
// Only print fixed diagnostics. Raw RPC messages and account details stay local.
template<class Client>
std::optional<cppgram::GroupCallRef> inspect(Client& client, const std::string& username,
                                             bool probe, const char*& stage) {
    stage = "resolve the group username";
    const auto peer = client.resolve(username);
    if (peer.kind == cppgram::PeerKind::User) {
        std::cerr << "RESULT group: FAIL - username points to a user or bot\n";
        return {};
    }
    std::cout << "RESULT group: PASS - group or channel resolved\n";
    bool member = true;
    if (probe) {
        stage = "check assistant membership";
        try {
            const auto status = client.get_chat_member(peer, client.resolve("me")).status;
            using S = cppgram::MemberStatus;
            member = status != S::Banned && status != S::Left;
            if (!member) std::cout << "RESULT membership: FAIL - left or banned\n";
            else if (status == S::Restricted) std::cout << "RESULT membership: WARN - restricted account\n";
            else std::cout << "RESULT membership: PASS\n";
        } catch (...) {
            std::cout << "RESULT membership: UNKNOWN - verify membership in Telegram\n";
        }
    }
    stage = "read group voice chat metadata";
    auto call = client.find_group_call(peer);
    if (!call) {
        std::cout << "RESULT voice_lookup: SKIP - no usable call reference. Check the group and start its voice chat.\n";
        return {};
    }
    if (probe) {
        stage = "read voice chat details";
        const auto info = client.get_group_call(*call, 1);
        if (info.schedule_date) {
            std::cout << "RESULT voice_lookup: SKIP - scheduled call. Start it first.\n";
            return {};
        }
        if (info.rtmp_stream) {
            std::cout << "RESULT voice_lookup: SKIP - use a regular voice chat instead of an RTMP stream.\n";
            return {};
        }
        if (info.join_muted)
            std::cout << "RESULT speaker: WARN - join-muted setting enabled. Check speaking rights.\n";
    }
    std::cout << "RESULT voice_lookup: PASS - " << (probe ? "active call" : "call reference") << std::endl;
    if (!member) return {};
    return call;
}
} // namespace voice_example
