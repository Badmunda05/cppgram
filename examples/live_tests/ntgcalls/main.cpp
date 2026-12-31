// SPDX-License-Identifier: MIT
#include <cppgram/group_call.h>
#include "engine.hpp"
#include "probe.hpp"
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
    const bool probe = argc == 3 && std::string_view(argv[1]) == "--probe";
    const bool check = argc == 3 && std::string_view(argv[1]) == "--check";
    const bool six = argc == 4 && std::string_view(argv[1]) == "--six";
    if (!probe && !six && !check && (argc != 4 || std::string_view(argv[1]) != "--live")) {
        std::cerr << "Usage: cppgram_ntgcalls --probe group_username | --check input.pcm | --live group_username input.pcm | --six group_username pcm_directory\n";
        return 2;
    }
    std::signal(SIGINT, stop);
    std::signal(SIGTERM, stop);
    const char* stage = "read a local stereo s16le PCM file";
    try {
        const auto input = probe ? std::filesystem::path{} : std::filesystem::canonical(argv[argc-1]);
        auto track = [&](int n) { return six ? input / (std::to_string(n) + ".pcm") : input; };
        if (six) {
            for (int n = 1; n <= 6; ++n) {
                if (!std::filesystem::is_regular_file(track(n)) || std::filesystem::file_size(track(n)) != 4 * 384000)
                    throw std::runtime_error("expected six four-second clips");
            }
        }
        auto path = track(1);
        if (!probe && (!std::filesystem::is_regular_file(path) || !std::ifstream(path, std::ios::binary)))
            throw std::runtime_error("bad input");
        auto size = probe ? 0 : std::filesystem::file_size(path);
        if (!probe && (path.extension() != ".pcm" || size == 0 || size % 4)) throw std::runtime_error("bad PCM");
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
        std::cout << "RESULT assistant_session: PASS - signed-in user" << std::endl;
        auto call = voice_example::inspect(client, argv[2], probe, stage);
        if (probe || !call || interrupted) {
            client.disconnect();
            if (interrupted) return 130;
            if (probe) std::cout << "Probe complete. No call joined or audio sent.\n";
            return call ? 0 : 3;
        }
        stage = "join voice chat with speaker permission";
        voice_example::Engine engine(call->id, path.string());
        cppgram::GroupCallSession session(client, *call, engine);
        session.join(client.resolve("me"), false);
        stage = "play audio";
        try {
            std::cout << "Connected. Ctrl+C to leave.\n" << std::flush;
            const int count = six ? 6 : 1;
            for (int n = 1; n <= count && !interrupted; ++n) {
                const auto start = std::chrono::steady_clock::now();
                if (n > 1) {
                    stage = "switch audio source";
                    engine.next_file(track(n).string());
                }
                stage = "play audio";
                std::cout << "Playing " << n << "/" << count << std::endl;
                const auto deadline = start + std::chrono::seconds(size / 384000 + 30);
                while (!interrupted && !engine.wait_for_end()) {
                    if (std::chrono::steady_clock::now() > deadline) throw std::runtime_error("missing EOF");
                }
                if (interrupted) break;
                const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now() - start).count();
                std::cout << "EOF " << n << "/" << count << " after " << elapsed << " ms" << std::endl;
                if (six && elapsed < 1000) {
                    stage = "verify playback duration (early EOF)";
                    throw std::runtime_error("early EOF");
                }
            }
        } catch (...) {
            try { session.leave(); } catch (...) { std::cerr << "Check the assistant's call status.\n"; }
            throw;
        }
        stage = "leave voice chat";
        session.leave();
        client.disconnect();
        if (interrupted) return 130;
        if (six) std::cout << "RESULT voice_transport: PASS - 6 EOF events, left call. Listener check required.\n";
        return 0;
    } catch (const cppgram::mtproto::RpcError& e) {
        std::cerr << "Could not " << stage << " (RPC " << e.code() << ")";
        const auto& reason = e.rpc_message();
        for (const char* known : {"USERNAME_INVALID", "USERNAME_NOT_OCCUPIED", "CHANNEL_PRIVATE",
                                  "CHANNEL_INVALID", "GROUPCALL_INVALID", "GROUPCALL_FORBIDDEN",
                                  "CHAT_ADMIN_REQUIRED", "USER_NOT_PARTICIPANT", "AUTH_KEY_UNREGISTERED"})
            if (reason == known) std::cerr << " " << known;
        std::cerr << ".\n";
        return 1;
    } catch (...) {
        std::cerr << "Could not " << stage << ".\n";
        return 1;
    }
}
