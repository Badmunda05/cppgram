// SPDX-License-Identifier: MIT
#include "probe.hpp"
#include <stdexcept>

// Compile against the real SDK interface, then exercise only the fake below.
template std::optional<cppgram::GroupCallRef> voice_example::inspect<cppgram::Client>(
    cppgram::Client&, const std::string&, bool, const char*&);

struct Fake {
    int mode;
    cppgram::PeerRef resolve(const std::string& name) {
        cppgram::PeerRef p;
        p.kind = mode == 1 || name == "me" ? cppgram::PeerKind::User : cppgram::PeerKind::Channel;
        return p;
    }
    cppgram::ChatMember get_chat_member(cppgram::PeerRef, cppgram::PeerRef) {
        if (mode == 6) throw std::runtime_error("unavailable");
        cppgram::ChatMember m;
        m.status = mode == 2 ? cppgram::MemberStatus::Left : cppgram::MemberStatus::Member;
        return m;
    }
    std::optional<cppgram::GroupCallRef> find_group_call(cppgram::PeerRef) {
        if (mode == 3) return {};
        return cppgram::GroupCallRef{};
    }
    cppgram::GroupCallInfo get_group_call(cppgram::GroupCallRef, int) {
        cppgram::GroupCallInfo info;
        if (mode == 4) info.schedule_date = 1;
        info.rtmp_stream = mode == 5;
        info.join_muted = mode == 7;
        return info;
    }
};

int main() {
    const char* stage = "";
    for (int mode = 0; mode <= 7; ++mode) {
        Fake client{mode};
        auto result = voice_example::inspect(client, "example", true, stage);
        if (result.has_value() != (mode == 0 || mode >= 6)) return 1;
    }
    std::cout << "Offline voice lookup scenarios passed: 8\n";
}
