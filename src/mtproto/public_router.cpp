// SPDX-License-Identifier: MIT
#include "cppgram/mtproto/public_router.h"
namespace cppgram::mtproto::public_api {

DcRouter::DcRouter(Routes routes, std::int32_t initial_dc)
    : routes_(std::move(routes)), active_dc_(initial_dc) {
    require(routes_.contains(initial_dc), "initial DC is missing from route table");
    const auto api_id = routes_.at(initial_dc).api.api_id;
    require(api_id > 0, "invalid API ID");
    for (const auto& [dc, opts] : routes_)
        require(dc == opts.dc_id && dc > 0 && opts.api.api_id == api_id,
                "route DC or API ID mismatch");
    connection(initial_dc);
}

ConnectedClient& DcRouter::connection(std::int32_t dc) {
    if (auto it = connections_.find(dc); it != connections_.end()) return *it->second;
    auto it = routes_.find(dc);
    if (it == routes_.end()) throw std::runtime_error("requested DC has no configured endpoint");
    auto created = std::make_unique<ConnectedClient>(it->second);
    auto& result = *created;
    connections_.emplace(dc, std::move(created));
    return result;
}

void DcRouter::mark_authorized(std::int32_t dc) {
    require(connections_.contains(dc), "DC session is not open");
    authorized_.insert(dc);
}

MtSession& DcRouter::resolve(MtSession& source, std::int32_t source_dc, Migration redirect) {
    const bool needs_auth = redirect.kind == MigrationKind::file || redirect.kind == MigrationKind::user;
    if (needs_auth && !authorized(source_dc) && !authorized(redirect.dc_id))
        throw std::runtime_error("redirect requires a known authorized DC");
    auto& target = connection(redirect.dc_id).session();
    if (needs_auth && !authorized(redirect.dc_id)) {
        auto result = transfer_authorization(source, target, redirect.dc_id);
        if (!std::holds_alternative<ty::auth_authorization>(result.value))
            throw std::runtime_error("target DC did not return a full authorization");
        authorized_.insert(redirect.dc_id);
    }
    // PHONE/NETWORK redirects during login use separate, initialized sessions.
    // If the account is already authorized, NETWORK is ambiguous: require an
    // explicit application decision instead of replaying a protected request.
    if (redirect.kind == MigrationKind::network && authorized(source_dc) && !authorized(redirect.dc_id))
        throw std::runtime_error("authorized NETWORK_MIGRATE needs explicit target authorization");
    return target;
}
} // namespace cppgram::mtproto::public_api
