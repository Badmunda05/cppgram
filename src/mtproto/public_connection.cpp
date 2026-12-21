// SPDX-License-Identifier: MIT
#include "cppgram/mtproto/public_connection.h"
#include "cppgram/session_crypto.h"

namespace cppgram::mtproto::public_api {
namespace {
class PlainAdapter final : public PlainChannel {
public:
    explicit PlainAdapter(Connection& conn) : connection_(conn) {}
    void send_plain(const Bytes& packet) override { connection_.send_packet(packet); }
    Bytes receive_plain() override { return connection_.receive_packet(); }
private:
    Connection& connection_;
};
}

ConnectedClient::ConnectedClient(const ConnectOptions& options) {
    require(options.api.api_id > 0 && !options.host.empty() && options.port > 0 &&
            options.dc_id > 0 && options.timeout_ms > 0, "invalid connection options");
    SessionData data;
    if (options.existing_session) {
        data = *options.existing_session;
        require(data.dc_id == options.dc_id && data.auth_key.size() == 256,
                "existing session has wrong DC or invalid key size");
    }
    connection_.set_connect_timeout(options.timeout_ms);
    connection_.connect(options.host, options.port);
    connection_.set_receive_timeout(options.timeout_ms);
    if (!options.existing_session) {
        PlainAdapter plain(connection_);
        HandshakeOptions handshake{options.dc_id, options.server_keys};
        auto key = create_auth_key(plain, handshake);
        data.dc_id = options.dc_id;
        data.auth_key = std::move(key.auth_key);
        data.server_salt = key.server_salt;
        data.time_offset = key.time_offset;
    }
    session_ = std::make_unique<MtSession>(connection_, std::move(data));
    session_->set_request_timeout(std::chrono::milliseconds(options.timeout_ms));
    client_ = std::make_unique<Client>(*session_, options.api);
    config_ = client_->initialize();
}
void ConnectedClient::save_session(const std::string& path, bool require_passphrase) const {
    require(!path.empty(), "session path required");
    if (require_passphrase && !cppgram::session_crypto::passphrase_from_env())
        throw std::runtime_error("set CPPGRAM_SESSION_PASSPHRASE before saving a session");
    save_session_file(path, session_->data());
}
std::unique_ptr<ConnectedClient> connect_saved(ConnectOptions options, const std::string& path) {
    require(!path.empty() && !options.existing_session, "ambiguous saved session options");
    SessionData data;
    if (!load_session_file(path, data))
        throw std::runtime_error("saved session not found");
    require(data.dc_id == options.dc_id, "saved session belongs to another DC");
    options.existing_session = std::move(data);
    return std::make_unique<ConnectedClient>(options);
}
} // namespace cppgram::mtproto::public_api
