// SPDX-License-Identifier: MIT
#include <cppgram/group_call.h>
#include "engine.hpp"
#include <csignal>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sys/stat.h>
#include <unistd.h>

namespace {
volatile std::sig_atomic_t interrupted = 0;
void stop(int) { interrupted = 1; }
std::string required(const char* key) {
    const auto* s = std::getenv(key);
    if (!s || !*s) throw std::runtime_error(key);
    return s;
}
}

int main(int argc, char** argv) {
    const bool check = argc == 3 && std::string_view(argv[1]) == "--check";
    if (!check && (argc != 4 || std::string_view(argv[1]) != "--live")) {
        std::cerr << "Usage: cppgram_ntgcalls --check input.pcm | --live group_username input.pcm\n";
        return 2;
    }
    std::signal(SIGINT, stop);
    std::signal(SIGTERM, stop);
    const char* stage = "read a local stereo s16le PCM file";
    try {
        auto path = std::filesystem::canonical(argv[argc-1]);
        if (!std::filesystem::is_regular_file(path) || !std::ifstream(path, std::ios::binary))
            throw std::runtime_error("bad input");
        auto size = std::filesystem::file_size(path);
        if (path.extension() != ".pcm" || size == 0 || size % 4) throw std::runtime_error("bad PCM");
        if (check) {
            stage = "initialize NTgCalls and attach PCM";
            voice_example::Engine engine(-1, path.string());
            engine.join_payload();
            engine.stop();
            std::cout << "NTgCalls source prepared. No Telegram join attempted.\n";
            return 0;
        }
        stage = "load TG_API_ID, TG_API_HASH and a private TG_SESSION file";
        cppgram::ClientOptions options;
        options.api_id = std::stoi(required("TG_API_ID"));
        options.api_hash = required("TG_API_HASH");
        options.session_path = required("TG_SESSION");
        struct stat st{};
        if (lstat(options.session_path.c_str(), &st) || !S_ISREG(st.st_mode) ||
            st.st_uid != geteuid() || (st.st_mode & 077) || !st.st_size)
            throw std::runtime_error("unsafe session");
        stage = "restore a signed-in user session";
        cppgram::Client client(options);
        client.connect();
        if (!client.probe_session() || client.get_me().is_bot) throw std::runtime_error("user required");
        stage = "find an existing active voice chat";
        auto peer = client.resolve(argv[2]);
        if (peer.kind == cppgram::PeerKind::User) throw std::runtime_error("group required");
        auto call = client.find_group_call(peer);
        if (!call || interrupted) throw std::runtime_error("no call");
        stage = "join voice chat with speaker permission";
        voice_example::Engine engine(call->id, path.string());
        cppgram::GroupCallSession session(client, *call, engine);
        session.join(client.resolve("me"), false);
        stage = "play audio";
        try {
            std::cout << "Connected. Ctrl+C to leave.\n" << std::flush;
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(size / 384000 + 30);
            while (!interrupted && !engine.wait_for_end()) {
                if (std::chrono::steady_clock::now() > deadline) throw std::runtime_error("missing EOF");
            }
        } catch (...) {
            try { session.leave(); } catch (...) { std::cerr << "Check the assistant's call status.\n"; }
            throw;
        }
        stage = "leave voice chat";
        session.leave();
        client.disconnect();
        return 0;
    } catch (...) {
        std::cerr << "Could not " << stage << ".\n";
        return 1;
    }
}
