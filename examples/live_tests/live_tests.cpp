// cppgram live Telegram tests.
//
// One binary, one test per name. Each test is independent and never fakes a result: it talks to real Telegram
// (or to the proxy you configure) and reports PASS, FAIL, SKIP or NOT_SUPPORTED.
//
//   cppgram_live_tests <test>      test is one of: reconnect, flood_wait, socks5, session_restore,
//                                  mtproto_proxy, padded_framing, all
//
// Exit codes: 0 PASS, 1 FAIL, 2 usage error, 3 SKIP, 4 NOT_SUPPORTED. For "all": 1 if any test FAILs, else 0.
//
// Secrets (TG_API_HASH, TG_BOT_TOKEN, proxy secret, SOCKS5 password, CPPGRAM_SESSION_PASSPHRASE) are read from
// the environment only and are never printed. Session files are written to TG_LIVE_DIR and never printed.
// See guides/LIVE_TESTS.md for prerequisites and environment variables.

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "cppgram/client.h"
#include "private_roundtrip.hpp"
#include "file_compare.hpp"
#include "route_scan.hpp"
#include "cppgram/mtproto/connection.h"
#include "cppgram/mtproto/proxy_secret.h"
#include "cppgram/mtproto/session.h"
#include "cppgram/mtproto/socks5.h"
#include "cppgram/session_crypto.h"

namespace {

using namespace std::chrono_literals;

const char* const kPassphraseEnv = "CPPGRAM_SESSION_PASSPHRASE";

enum class Outcome { Pass, Fail, Skip, NotSupported };

struct Result {
    Outcome outcome;
    std::string detail;  // never contains secrets
};

const char* outcome_name(Outcome o) {
    switch (o) {
        case Outcome::Pass: return "PASS";
        case Outcome::Fail: return "FAIL";
        case Outcome::Skip: return "SKIP";
        case Outcome::NotSupported: return "NOT_SUPPORTED";
    }
    return "FAIL";
}

int exit_code(Outcome o) {
    switch (o) {
        case Outcome::Pass: return 0;
        case Outcome::Fail: return 1;
        case Outcome::Skip: return 3;
        case Outcome::NotSupported: return 4;
    }
    return 1;
}

Result pass(std::string d) { return {Outcome::Pass, std::move(d)}; }
Result fail(std::string d) { return {Outcome::Fail, std::move(d)}; }
Result skip(std::string d) { return {Outcome::Skip, std::move(d)}; }
Result unsupported(std::string d) { return {Outcome::NotSupported, std::move(d)}; }

std::string env_or(const char* name, const std::string& fallback = "") {
    const char* v = std::getenv(name);
    return (v && *v) ? std::string(v) : fallback;
}

std::optional<std::string> env_opt(const char* name) {
    const char* v = std::getenv(name);
    if (!v || !*v) return std::nullopt;
    return std::string(v);
}

// Telegram production DC addresses, same table as examples/live_check.cpp.
const std::map<int, std::string> kDcAddresses = {
    {1, "149.154.175.53"},
    {2, "149.154.167.51"},
    {3, "149.154.175.100"},
    {4, "149.154.167.91"},
    {5, "91.108.56.130"},
};

struct Config {
    std::int32_t api_id = 0;
    std::string api_hash;
    std::string bot_token;
    std::int32_t dc_id = 2;
    std::string dc_ip;
    std::string live_dir = ".";
    bool debug = false;
};

// Reads the common settings. Returns a reason string when the credentials are missing.
std::optional<std::string> load_config(Config& cfg) {
    const std::string api_id = env_or("TG_API_ID");
    cfg.api_hash = env_or("TG_API_HASH");
    cfg.bot_token = env_or("TG_BOT_TOKEN");
    cfg.live_dir = env_or("TG_LIVE_DIR", ".");
    cfg.debug = env_or("TG_DEBUG", "0") == "1";
    try {
        cfg.dc_id = std::stoi(env_or("TG_DC", "2"));
    } catch (const std::exception&) {
        return "TG_DC must be a number from 1 to 5";
    }
    const auto addr = kDcAddresses.find(cfg.dc_id);
    if (addr == kDcAddresses.end()) return "TG_DC must be a number from 1 to 5";
    cfg.dc_ip = addr->second;
    if (api_id.empty() || cfg.api_hash.empty()) return "set TG_API_ID and TG_API_HASH";
    try {
        cfg.api_id = std::stoi(api_id);
    } catch (const std::exception&) {
        return "TG_API_ID must be a number";
    }
    if (cfg.bot_token.empty()) return "set TG_BOT_TOKEN (the bot is used for login_bot)";
    std::filesystem::create_directories(cfg.live_dir);
    return std::nullopt;
}

// Tests that talk to Telegram call this after their own offline checks, so a missing credential is a SKIP.
std::optional<Result> credentials_or_skip(Config& cfg) {
    if (auto err = load_config(cfg)) return skip(*err);
    return std::nullopt;
}

cppgram::ClientOptions base_options(const Config& cfg, const std::string& session_file) {
    cppgram::ClientOptions o;
    o.api_id = cfg.api_id;
    o.api_hash = cfg.api_hash;
    o.dc_id = cfg.dc_id;
    o.dc_ip = cfg.dc_ip;
    o.dc_port = 443;
    o.session_path = (std::filesystem::path(cfg.live_dir) / session_file).string();
    o.debug = cfg.debug;
    return o;
}

// Logs in as the bot and calls get_me. Returns a short description on success. Never includes the token.
std::string login_and_get_me(cppgram::Client& client, const Config& cfg) {
    client.login_bot(cfg.bot_token);
    const cppgram::User me = client.get_me();
    if (!me.is_bot) throw std::runtime_error("get_me returned a non-bot account for a bot login");
    return "get_me ok (bot id " + std::to_string(me.id) + ")";
}

// Converts an exception from the library into a FAIL detail, labelled with the stage. Messages never hold secrets.
Result failure_from(const std::string& stage, const std::exception& e) {
    return fail(stage + ": " + e.what());
}

// ---------------------------------------------------------------------------------------------------------------
// Local TCP relay used by the reconnect test. It forwards bytes unchanged between the client and Telegram, so
// Telegram sees a normal MTProto connection. The test closes it to create a real network drop, then reopens it.
// ---------------------------------------------------------------------------------------------------------------
class TcpRelay {
public:
    TcpRelay(std::string upstream_ip, std::uint16_t upstream_port)
        : upstream_ip_(std::move(upstream_ip)), upstream_port_(upstream_port) {}

    ~TcpRelay() { stop(); }

    // Starts listening on 127.0.0.1 with an ephemeral port and returns that port.
    std::uint16_t start() {
        want_listen_ = true;
        thread_ = std::thread([this] { accept_loop(); });
        for (int i = 0; i < 200 && !listening_; ++i) std::this_thread::sleep_for(5ms);
        if (!listening_) throw std::runtime_error("relay failed to listen");
        return port_;
    }

    // Closes the listener and every open pipe, which looks like a dropped network connection to the client.
    unsigned accepted() const { return accepted_.load(); }

    void drop() {
        want_listen_ = false;
        // Wait for the accept loop to retire the listener before draining pipes.
        for (int i = 0; i < 400 && listening_; ++i) std::this_thread::sleep_for(5ms);
        close_pipes();
    }

    // Starts listening again on the same port.
    void reopen() { want_listen_ = true; }

    void stop() {
        if (!thread_.joinable()) return;
        stop_ = true;
        thread_.join();
        close_pipes();
    }

private:
    struct Pipe {
        int client_fd = -1;
        int upstream_fd = -1;
        std::thread to_upstream;
        std::thread to_client;
    };

    static void pump(int from, int to) {
        char buf[4096];
        for (;;) {
            const ssize_t n = ::recv(from, buf, sizeof buf, 0);
            if (n <= 0) return;
            ssize_t off = 0;
            while (off < n) {
                const ssize_t w = ::send(to, buf + off, static_cast<std::size_t>(n - off), MSG_NOSIGNAL);
                if (w <= 0) return;
                off += w;
            }
        }
    }

    bool open_listener() {
        const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
        if (fd < 0) return false;
        int one = 1;
        ::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        addr.sin_port = htons(port_);  // 0 on the first call: the kernel picks a port
        if (::bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0 || ::listen(fd, 16) != 0) {
            ::close(fd);
            return false;
        }
        socklen_t len = sizeof addr;
        ::getsockname(fd, reinterpret_cast<sockaddr*>(&addr), &len);
        port_ = ntohs(addr.sin_port);
        listen_fd_ = fd;
        return true;
    }

    bool connect_upstream(int& out) {
        const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
        if (fd < 0) return false;
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(upstream_port_);
        if (::inet_pton(AF_INET, upstream_ip_.c_str(), &addr.sin_addr) != 1 ||
            ::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0) {
            ::close(fd);
            return false;
        }
        out = fd;
        return true;
    }

    void accept_loop() {
        while (!stop_) {
            if (!want_listen_ && listen_fd_ >= 0) {
                ::close(listen_fd_);
                listen_fd_ = -1;
                listening_ = false;
            }
            if (want_listen_ && listen_fd_ < 0 && !open_listener()) {
                std::this_thread::sleep_for(50ms);
                continue;
            }
            if (listen_fd_ < 0) {
                std::this_thread::sleep_for(20ms);
                continue;
            }
            listening_ = true;
            pollfd pfd{listen_fd_, POLLIN, 0};
            if (::poll(&pfd, 1, 50) <= 0 || !(pfd.revents & POLLIN)) continue;
            const int client = ::accept(listen_fd_, nullptr, nullptr);
            if (client < 0) continue;
            int upstream = -1;
            if (!connect_upstream(upstream)) {
                ::close(client);
                continue;
            }
            auto pipe = std::make_unique<Pipe>();
            pipe->client_fd = client;
            pipe->upstream_fd = upstream;
            pipe->to_upstream = std::thread(pump, client, upstream);
            pipe->to_client = std::thread(pump, upstream, client);
            std::lock_guard<std::mutex> lock(mutex_);
            pipes_.push_back(std::move(pipe));
            ++accepted_;
        }
        if (listen_fd_ >= 0) {
            ::close(listen_fd_);
            listen_fd_ = -1;
        }
        listening_ = false;
    }

    // Shuts down every pipe so both pump threads exit, then joins and closes the sockets.
    void close_pipes() {
        std::vector<std::unique_ptr<Pipe>> closing;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            closing.swap(pipes_);
        }
        for (auto& p : closing) {
            ::shutdown(p->client_fd, SHUT_RDWR);
            ::shutdown(p->upstream_fd, SHUT_RDWR);
        }
        for (auto& p : closing) {
            if (p->to_upstream.joinable()) p->to_upstream.join();
            if (p->to_client.joinable()) p->to_client.join();
            ::close(p->client_fd);
            ::close(p->upstream_fd);
        }
    }

    std::string upstream_ip_;
    std::uint16_t upstream_port_;
    std::uint16_t port_ = 0;
    int listen_fd_ = -1;
    std::atomic<unsigned> accepted_{0};
    std::atomic<bool> want_listen_{false};
    std::atomic<bool> listening_{false};
    std::atomic<bool> stop_{false};
    std::mutex mutex_;
    std::vector<std::unique_ptr<Pipe>> pipes_;
    std::thread thread_;
};

// ---------------------------------------------------------------------------------------------------------------
// Tests
// ---------------------------------------------------------------------------------------------------------------

// 1. Reconnect after a real network drop. The client talks to Telegram through the local relay. The relay is
//    closed for a few seconds, so run() loses the connection, backs off, and reconnects when the relay reopens.
Result test_reconnect() {
    Config cfg;
    if (auto s = credentials_or_skip(cfg)) return *s;
    std::string stage = "relay setup";
    try {
        // login_bot can move to a different DC. Route every production DC
        // through its own listener so the authenticated socket stays in scope.
        std::map<int, std::unique_ptr<TcpRelay>> relays;
        auto o = base_options(cfg, "live-reconnect.session");
        for (const auto& [dc, ip] : kDcAddresses) {
            auto& relay = relays[dc];
            relay = std::make_unique<TcpRelay>(ip, 443);
            const auto port = relay->start();
            o.dc_addresses.push_back({dc, "127.0.0.1", port});
            if (dc == cfg.dc_id) {
                o.dc_ip = "127.0.0.1";
                o.dc_port = port;
            }
        }
        o.auto_reconnect = true;
        o.max_reconnects = 10;
        o.keepalive_ms = 5000;
        cppgram::Client client(o);
        stage = "connect and login";
        client.connect();
        client.login_bot(cfg.bot_token);
        const auto before = client.get_me();
        if (!before.is_bot) return fail("expected a bot account");

        stage = "identify authenticated DC";
        cppgram::mtproto::SessionData data;
        if (!cppgram::mtproto::load_session_file(o.session_path, data) || !relays.count(data.dc_id))
            return fail("could not identify the saved session DC");
        auto& active = *relays.at(data.dc_id);
        const unsigned baseline = active.accepted();
        if (baseline == 0) return fail("the authenticated DC did not use its local relay");
        std::cout << "Reconnect: initial DC " << cfg.dc_id << ", authenticated DC " << data.dc_id << std::endl;

        // Ignore every login and migration event. Connected alone is emitted
        // before the session is authorized, so wait for the auth probe too.
        std::atomic<bool> armed{false}, reconnecting{false}, connected{false}, authorized{false};
        client.on_connection_state([&](cppgram::Client&, cppgram::Client::ConnectionEvent event) {
            if (!armed.load()) return;
            using Event = cppgram::Client::ConnectionEvent;
            if (event == Event::Reconnecting) reconnecting = true;
            if (event == Event::Connected && reconnecting.load() && active.accepted() > baseline)
                connected = true;
        });
        client.on_auth_state([&](cppgram::Client&, cppgram::AuthState state) {
            if (connected.load() && state == cppgram::AuthState::Authorized) authorized = true;
        });
        stage = "run and reconnect";
        std::exception_ptr run_error;
        std::atomic<bool> done{false};
        std::jthread runner([&](std::stop_token token) {
            std::stop_callback stop(token, [&] { client.stop(); });
            try { client.run(); } catch (...) { run_error = std::current_exception(); }
            done = true;
        });
        std::this_thread::sleep_for(2s);
        armed = true;
        active.drop();
        std::this_thread::sleep_for(4s);
        active.reopen();
        const auto deadline = std::chrono::steady_clock::now() + 90s;
        while (!authorized.load() && !done.load() && std::chrono::steady_clock::now() < deadline)
            std::this_thread::sleep_for(100ms);
        client.stop();
        runner.join();
        if (run_error) std::rethrow_exception(run_error);
        if (!reconnecting.load()) return fail("no Reconnecting after the authenticated relay drop");
        if (active.accepted() <= baseline) return fail("no new TCP connection through the authenticated relay");
        if (!connected.load()) return fail("new connection did not reach Connected");
        if (!authorized.load()) return fail("connection restored but authorization not confirmed");
        stage = "get_me after reconnect";
        const auto after = client.get_me();
        client.disconnect();
        if (!after.is_bot || after.id != before.id) return fail("identity changed after reconnect");
        return pass("authenticated relay dropped, new TCP connection, session restored, same bot verified");
    } catch (const std::exception& e) {
        return failure_from(stage, e);
    }
}

// 2. FLOOD_WAIT. The test makes ordinary calls only and never sends extra requests to trigger a limit. PASS needs
//    a real FLOOD_WAIT that the library handled and then recovered from. Otherwise the result is SKIP.
Result test_flood_wait() {
    Config cfg;
    if (auto s = credentials_or_skip(cfg)) return *s;
    cppgram::Client client(base_options(cfg, "live-flood.session"));
    std::atomic<int> flood_events{0};
    client.on_rpc_error([&](cppgram::Client&, std::int32_t, const std::string& name) {
        if (name.rfind("FLOOD_WAIT", 0) == 0) ++flood_events;
    });
    try {
        client.connect();
        const std::string me = login_and_get_me(client, cfg);
        client.disconnect();
        if (flood_events.load() == 0) {
            return skip("no FLOOD_WAIT happened in this run; " + me +
                        ". The test does not trigger rate limits on purpose, so it cannot prove FLOOD_WAIT handling.");
        }
        return pass("FLOOD_WAIT observed " + std::to_string(flood_events.load()) +
                    " time(s) and the request still completed; " + me);
    } catch (const std::exception& e) {
        client.disconnect();
        if (flood_events.load() > 0) {
            return fail("FLOOD_WAIT observed but the request did not complete: " + std::string(e.what()));
        }
        return failure_from("login/get_me", e);
    }
}

// 3. SOCKS5 to Telegram. Needs a SOCKS5 proxy you are allowed to use.
Result test_socks5() {
    const auto host = env_opt("TG_SOCKS5_HOST");
    const auto port_text = env_opt("TG_SOCKS5_PORT");
    if (!host || !port_text) return skip("set TG_SOCKS5_HOST and TG_SOCKS5_PORT to run this test");
    Config cfg;
    if (auto s = credentials_or_skip(cfg)) return *s;

    cppgram::mtproto::Socks5Options s;
    s.proxy_host = *host;
    try {
        s.proxy_port = static_cast<std::uint16_t>(std::stoi(*port_text));
    } catch (const std::exception&) {
        return fail("TG_SOCKS5_PORT must be a number");
    }
    const auto user = env_opt("TG_SOCKS5_USER");
    const auto pass_text = env_opt("TG_SOCKS5_PASS");
    if (user != pass_text && !(user && pass_text)) {
        return fail("TG_SOCKS5_USER and TG_SOCKS5_PASS must be set together");
    }
    if (user && pass_text) s.auth = cppgram::mtproto::Socks5Auth{*user, *pass_text};

    cppgram::ClientOptions o = base_options(cfg, "live-socks5.session");
    o.socks5 = s;
    cppgram::Client client(o);
    try {
        client.connect();
        const std::string me = login_and_get_me(client, cfg);
        client.disconnect();
        return pass("connected to Telegram through SOCKS5; " + me);
    } catch (const cppgram::mtproto::Socks5Error& e) {
        client.disconnect();
        return fail("SOCKS5 stage failed (reply " + std::to_string(e.reply_code()) + "): " + e.what());
    } catch (const std::exception& e) {
        client.disconnect();
        return failure_from("connect via SOCKS5", e);
    }
}

// 4. Encrypted session restore. Requires CPPGRAM_SESSION_PASSPHRASE. Steps:
//    a) fresh login, session saved encrypted; b) wrong passphrase must be refused; c) a new Client reuses the
//    saved key with no new handshake (key bytes unchanged) and get_me works.
Result test_session_restore() {
    std::int64_t bot_id = 0;
    const auto passphrase = env_opt(kPassphraseEnv);
    if (!passphrase) return skip("set CPPGRAM_SESSION_PASSPHRASE to run this test");
    Config cfg;
    if (auto s = credentials_or_skip(cfg)) return *s;

    const std::string session_file = (std::filesystem::path(cfg.live_dir) / "live-restore.session").string();
    std::error_code ec;
    std::filesystem::remove(session_file, ec);

    std::string stage = "first login";
    try {
        {
            cppgram::Client first(base_options(cfg, "live-restore.session"));
            first.connect();
            first.login_bot(cfg.bot_token);
            const auto original = first.get_me();
            if (!original.is_bot) return fail("not a bot");
            bot_id = original.id;
            first.disconnect();
        }

        stage = "encryption check";
        std::vector<std::uint8_t> bytes;
        {
            std::ifstream in(session_file, std::ios::binary);
            if (!in) return fail("session file was not written");
            bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
        }
        if (!cppgram::session_crypto::is_encrypted(bytes)) return fail("session file is not encrypted");

        stage = "load saved key";
        cppgram::mtproto::SessionData saved;
        if (!cppgram::mtproto::load_session_file(session_file, saved) || saved.auth_key.size() != 256) {
            return fail("saved session has no 256-byte auth key");
        }

        stage = "wrong passphrase";
        {
            setenv(kPassphraseEnv, "wrong-passphrase-for-live-test", 1);
            bool refused = false;
            try {
                cppgram::mtproto::SessionData tmp;
                cppgram::mtproto::load_session_file(session_file, tmp);
            } catch (const cppgram::mtproto::SessionCorruptError&) {
                refused = true;
            }
            setenv(kPassphraseEnv, passphrase->c_str(), 1);
            if (!refused) return fail("a wrong passphrase was accepted");
        }

        stage = "restore";
        {
            cppgram::Client restored(base_options(cfg, "live-restore.session"));
            restored.connect();
            const cppgram::User me = restored.get_me();
            restored.disconnect();
            if (!me.is_bot || me.id != bot_id) return fail("restored identity mismatch");
        }

        stage = "key unchanged";
        cppgram::mtproto::SessionData after;
        cppgram::mtproto::load_session_file(session_file, after);
        if (after.auth_key != saved.auth_key || after.dc_id != saved.dc_id) {
            return fail("restore created a new auth key instead of reusing the saved one");
        }
        return pass("encrypted session saved, wrong passphrase refused, restored session reused the same key and get_me ok");
    } catch (const std::exception& e) {
        return failure_from(stage, e);
    }
}

// Shared runner for the two obfuscated MTProto proxy tests. The secret is validated before any network use.
Result run_mtproto_proxy(bool require_padded, const char* session_name) {
    const auto host = env_opt("TG_MTPROTO_PROXY_HOST");
    const auto port_text = env_opt("TG_MTPROTO_PROXY_PORT");
    const auto secret = env_opt("TG_MTPROTO_PROXY_SECRET");
    if (!host || !port_text || !secret) {
        return skip("set TG_MTPROTO_PROXY_HOST, TG_MTPROTO_PROXY_PORT and TG_MTPROTO_PROXY_SECRET to run this test");
    }

    cppgram::mtproto::ProxySecret parsed;
    try {
        parsed = cppgram::mtproto::parse_proxy_secret(*secret);
    } catch (const std::exception& e) {
        // The parser's messages name the rule that failed and never repeat the secret.
        return fail(std::string("TG_MTPROTO_PROXY_SECRET was not accepted: ") + e.what());
    }
    if (parsed.kind == cppgram::mtproto::ProxySecretKind::FakeTls) {
        return unsupported("fake-TLS (ee) proxy secrets are not supported by cppgram; use a plain or dd secret");
    }
    if (require_padded && parsed.kind != cppgram::mtproto::ProxySecretKind::PaddedIntermediate) {
        return skip("this test needs a dd-prefixed (padded-intermediate) secret");
    }

    cppgram::MtprotoProxyOptions p;
    p.host = *host;
    try {
        p.port = static_cast<std::uint16_t>(std::stoi(*port_text));
    } catch (const std::exception&) {
        return fail("TG_MTPROTO_PROXY_PORT must be a number");
    }
    p.secret = *secret;

    Config cfg;
    if (auto s = credentials_or_skip(cfg)) return *s;
    cppgram::ClientOptions o = base_options(cfg, session_name);
    o.mtproto_proxy = p;
    cppgram::Client client(o);
    try {
        client.connect();
        const std::string me = login_and_get_me(client, cfg);
        client.disconnect();
        const char* framing = parsed.kind == cppgram::mtproto::ProxySecretKind::PaddedIntermediate
                                  ? "padded-intermediate"
                                  : "intermediate";
        return pass(std::string("obfuscated proxy works with ") + framing + " framing; " + me);
    } catch (const std::exception& e) {
        client.disconnect();
        return failure_from("connect via MTProto proxy", e);
    }
}

// 5. MTProto obfuscated proxy compatibility (plain or dd secret).
Result test_mtproto_proxy() {
    // Proxy settings are checked before credentials, so offline runs report SKIP or NOT_SUPPORTED without network.
    if (!env_opt("TG_MTPROTO_PROXY_HOST")) {
        return skip("set TG_MTPROTO_PROXY_HOST, TG_MTPROTO_PROXY_PORT and TG_MTPROTO_PROXY_SECRET to run this test");
    }
    return run_mtproto_proxy(false, "live-mtproto-proxy.session");
}

// 6. Padded-intermediate framing through the proxy. Needs a dd-prefixed secret.
Result test_padded_framing() {
    if (!env_opt("TG_MTPROTO_PROXY_HOST")) {
        return skip("set TG_MTPROTO_PROXY_HOST, TG_MTPROTO_PROXY_PORT and a dd-prefixed TG_MTPROTO_PROXY_SECRET");
    }
    return run_mtproto_proxy(true, "live-padded.session");
}

// ---------------------------------------------------------------------------------------------------------------

using TestFn = Result (*)();

struct TestEntry {
    const char* name;
    TestFn fn;
};

// Deliberately excluded from "all". Only the launcher issues a fresh challenge.
// Only a private reply bearing the fresh challenge can select a document.
Result test_file_routes() {
    const auto codes = env_or("CPPGRAM_PRIVATE_CODE");
    const bool scanning = env_or("CPPGRAM_ROUTE_SCAN") == "1";
    const auto fixture = env_or("CPPGRAM_LOCAL_DOCUMENT");
    if ((!scanning && (fixture.empty() || codes.size() != 24)) || codes.empty() ||
        !env_opt("TG_LIVE_DIR") || !env_opt(kPassphraseEnv))
        return skip("use tools/validate_live.sh --file PATH or --scan COUNT");
    Config cfg;
    if (auto s = credentials_or_skip(cfg)) return *s;
    std::string stage = "local file";
    try {
        namespace fs = std::filesystem;
        release_check::Scan scan(codes);
        const auto local_size = scanning ? 0 : fs::file_size(fixture);
        if (!scanning && (!fs::is_regular_file(fixture) || !local_size || local_size > 64 * 1024 * 1024))
            return fail("expected a regular file, 1 byte to 64 MiB");
        stage = "login";
        const auto opts = base_options(cfg, "routes.session");
        cppgram::Client home(opts);
        home.connect();
        home.login_bot(cfg.bot_token);
        const auto me = home.get_me();
        if (!me.is_bot || me.username.empty()) return fail("bot identity missing");
        cppgram::mtproto::SessionData saved;
        if (!cppgram::mtproto::load_session_file(opts.session_path, saved) || !kDcAddresses.count(saved.dc_id))
            return fail("authenticated DC unknown");
        const int origin = saved.dc_id;
        std::optional<Result> result;
        auto prompt = [&] {
            std::cout << "Document " << scan.index + 1 << "/" << scan.codes.size()
                      << " in PRIVATE chat with @" << me.username
                      << ": REPLY to " << (scanning ? "a different forwarded document" : "the original document")
                      << " with:\n/cppgram_" << scan.codes.at(scan.index) << std::endl;
        };
        bool started = false;
        home.on_message(cppgram::filters::private_chat(), [&](cppgram::Client& c, const cppgram::Message& m) {
            if (started || !scan.accepts(m.chat.id) || !release_check::matches(m, scan.codes.at(scan.index))) return;
            if (!m.reply_to_id || *m.reply_to_id <= 0) {
                std::cout << "Use Reply on the file, then send the same command." << std::endl;
                return;
            }
            started = true;
            try {
                stage = "read replied document";
                const auto messages = c.get_messages(m.chat, {*m.reply_to_id});
                if (messages.size() != 1) throw std::runtime_error("missing reply");
                const auto& doc = messages.front();
                const auto dc = doc.media.dc_id;
                if (doc.id != *m.reply_to_id || doc.chat.kind != m.chat.kind || doc.chat.id != m.chat.id ||
                    doc.outgoing) throw std::runtime_error("wrong chat");
                if (doc.media.kind != cppgram::MediaKind::Document || doc.media.size <= 0 ||
                    doc.media.size > 64 * 1024 * 1024 || scan.repeated(doc.media.id) || !kDcAddresses.count(dc)) {
                    std::cout << "Choose a different incoming document (1 byte to 64 MiB), then reuse this command." << std::endl;
                    started = false;
                    return;
                }
                const auto size = static_cast<std::uint64_t>(doc.media.size);
                if (!scanning && local_size != size) throw std::runtime_error("wrong size");
                std::unique_ptr<cppgram::Client> remote;
                if (dc != origin) {
                    stage = "connect file DC";
                    auto target = base_options(cfg, "file-" + std::to_string(scan.index) + ".session");
                    target.dc_id = dc;
                    target.dc_ip = kDcAddresses.at(dc);
                    remote = std::make_unique<cppgram::Client>(target);
                    remote->connect();
                    stage = "authorize file DC";
                    const auto auth = c.export_authorization(dc);
                    if (remote->import_authorization(auth.id, auth.bytes) != me.id)
                        throw std::runtime_error("identity mismatch");
                }
                stage = "download on file DC";
                const auto path = fs::path(cfg.live_dir) / "received.bin";
                std::ofstream out;
                out.exceptions(std::ios::badbit | std::ios::failbit);
                out.open(path, std::ios::binary);
                auto& file_client = remote ? *remote : c;
                const auto route = file_client.stream_document_on_file_dc(doc, out);
                out.close();
                stage = "compare document bytes";
                if (route.file_dc != dc || fs::file_size(path) != size) throw std::runtime_error("route or size");
                if (scanning) {
                    stage = "compare against direct file DC";
                    namespace tl = cppgram::mtproto::tl;
                    auto location = std::make_shared<tl::InputFileLocation>(tl::InputFileLocation{
                        tl::types::inputDocumentFileLocation{doc.media.id, doc.media.access_hash, doc.media.file_reference, ""}});
                    const bool match = release_check::matches_master(path, size, [&](std::uint64_t offset, int limit) {
                        tl::functions::upload_getFile req;
                        req.location = location;
                        req.offset = static_cast<std::int64_t>(offset);
                        req.limit = limit;
                        req.cdn_supported = false;
                        auto reply = file_client.invoke(req);
                        return std::move(std::get<tl::types::upload_file>(reply.value).bytes);
                    });
                    if (!match) throw std::runtime_error("master mismatch");
                } else if (!release_check::same_bytes(fixture, path, size)) {
                    throw std::runtime_error("local mismatch");
                }
                scan.record(m.chat.id, doc.media.id, dc != origin, route.verified_cdn_bytes == size);
                const std::string details = "home=" + std::to_string(origin) + " file=" + std::to_string(dc);
                std::cout << "RESULT cross_dc: " << (remote ? "PASS" : "SKIP") << " - " << details
                          << "\nRESULT cdn: " << (route.verified_cdn_bytes == size ? "PASS" : "SKIP")
                          << " - dc=" << route.cdn_dc << " verified=" << route.verified_cdn_bytes << "/" << size
                          << (route.cdn_dc == 0 ? " direct" : route.verified_cdn_bytes < size ? " fallback" : "")
                          << std::endl;
                if (!scan.done()) {
                    started = false;
                    prompt();
                    return;
                }
                if (scanning) {
                    result = pass(std::to_string(scan.index) + " matched direct reads, cross_dc=" +
                                  std::to_string(scan.cross) + " cdn=" + std::to_string(scan.cdn));
                } else result = pass(std::to_string(size) + " bytes matched the local file");
            } catch (...) { result = fail(stage); }
            c.stop();
        });
        stage = "wait for private reply";
        prompt();
        home.run();
        home.disconnect();
        return result.value_or(fail("no matching reply"));
    } catch (...) { return fail(stage); }
}

Result test_private_roundtrip() {
    const auto code = env_or("CPPGRAM_PRIVATE_CODE");
    if (code.size() != 24 || code.find_first_not_of("0123456789abcdef") != std::string::npos ||
        !env_opt("TG_LIVE_DIR") || !env_opt(kPassphraseEnv))
        return skip("use tools/validate_live.sh");
    Config cfg;
    if (auto s = credentials_or_skip(cfg)) return *s;
    std::string stage = "login";
    try {
        cppgram::Client client(base_options(cfg, "private.session"));
        client.connect();
        client.login_bot(cfg.bot_token);
        const auto me = client.get_me();
        if (!me.is_bot || me.username.empty()) return fail("bot identity missing");
        std::optional<Result> result;
        bool started = false;
        client.on_message(cppgram::filters::private_chat(), [&](cppgram::Client& c, const cppgram::Message& m) {
            if (started || !release_check::matches(m, code)) return;
            started = true;
            try {
                stage = "private peer lookup";
                auto peer = m.chat;
                if (!peer.has_access_hash) {
                    // Short updates may carry only a user ID. A read by message ID populates the peer cache.
                    const auto original = c.get_messages(m.chat, {m.id});
                    if (original.size() != 1 || original.front().id != m.id ||
                        original.front().chat.id != m.chat.id || !release_check::matches(original.front(), code))
                        throw std::runtime_error("could not validate private peer");
                    peer = original.front().chat;
                }
                release_check::exercise(c, peer, cfg.live_dir, code.substr(0, 8), stage);
                result = pass("edit read back, 4096 bytes verified, both test messages deleted");
            } catch (...) {
                result = fail(stage + " - inspect the private chat for leftover test messages");
            }
            c.stop();
        });
        std::cout << "Send this once in your PRIVATE chat with @" << me.username
                  << " within 3 minutes:\n/cppgram_" << code << std::endl;
        stage = "receive private command";
        client.run();
        client.disconnect();
        return result.value_or(fail("no matching private command"));
    } catch (...) {
        return fail(stage);
    }
}

const std::vector<TestEntry> kTests = {
    {"reconnect", test_reconnect},
    {"flood_wait", test_flood_wait},
    {"socks5", test_socks5},
    {"session_restore", test_session_restore},
    {"mtproto_proxy", test_mtproto_proxy},
    {"padded_framing", test_padded_framing},
};

void print_result(const std::string& name, const Result& r) {
    std::cout << "RESULT " << name << ": " << outcome_name(r.outcome) << " - " << r.detail << "\n";
    std::cout.flush();
}

Result run_one(const TestEntry& t) {
    // Each test is isolated: an exception escaping it becomes a FAIL for that test only.
    try {
        return t.fn();
    } catch (const std::exception& e) {
        return fail(std::string("unexpected error: ") + e.what());
    }
}

void usage() {
    std::cerr << "usage: cppgram_live_tests <test>\n  tests:";
    for (const auto& t : kTests) std::cerr << " " << t.name;
    std::cerr << " private_roundtrip file_routes all\n";
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        usage();
        return 2;
    }
    const std::string which = argv[1];

    std::vector<const TestEntry*> selected;
    static const TestEntry direct{"private_roundtrip", test_private_roundtrip};
    static const TestEntry routes{"file_routes", test_file_routes};
    if (which == routes.name) {
        selected.push_back(&routes);
    } else if (which == direct.name) {
        selected.push_back(&direct);
    } else if (which == "all") {
        for (const auto& t : kTests) selected.push_back(&t);
    } else {
        for (const auto& t : kTests) {
            if (which == t.name) selected.push_back(&t);
        }
    }
    if (selected.empty()) {
        usage();
        return 2;
    }

    int worst = 0;
    for (const TestEntry* t : selected) {
        const Result r = run_one(*t);
        print_result(t->name, r);
        if (r.outcome == Outcome::Fail) worst = 1;
        if (selected.size() == 1) return exit_code(r.outcome);
    }
    return worst;
}
