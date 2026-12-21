// SPDX-License-Identifier: MIT
#pragma once
#include "cppgram/mtproto/public_client.h"

namespace cppgram::mtproto::public_api {
struct ConnectOptions {
    PublicConnectionOptions api;
    std::string host;
    std::uint16_t port = 443;
    std::int32_t dc_id = 2;
    int timeout_ms = 10000;
    std::vector<RsaPublicKey> server_keys; // empty uses built-in production keys
    std::optional<SessionData> existing_session;
};

// Owns the TCP connection, MTSession and facade in dependency order. The
// constructor either establishes/initializes the session or throws; no silent
// fallback to different DC, credentials, or API layer.
class ConnectedClient {
public:
    explicit ConnectedClient(const ConnectOptions& options);
    ConnectedClient(const ConnectedClient&) = delete;
    ConnectedClient& operator=(const ConnectedClient&) = delete;
    Client& client() noexcept { return *client_; }
    MtSession& session() noexcept { return *session_; }
    const tl::Config& config() const noexcept { return config_; }
    const SessionData& session_data() const noexcept { return session_->data(); }
    // Requires explicit application policy; never silently creates/replaces a session file.
    void save_session(const std::string& path, bool require_passphrase = true) const;
private:
    Connection connection_;
    std::unique_ptr<MtSession> session_;
    std::unique_ptr<Client> client_;
    tl::Config config_;
};
// Load a saved session for this DC before connecting. Missing file is an error.
std::unique_ptr<ConnectedClient> connect_saved(ConnectOptions options, const std::string& path);
} // namespace cppgram::mtproto::public_api
