// SPDX-License-Identifier: MIT
#pragma once
#include "cppgram/mtproto/public_connection.h"
#include "cppgram/mtproto/public_dc.h"
#include <map>

namespace cppgram::mtproto::public_api {
// An opt-in owner for an application's DC endpoint table. All endpoints are
// supplied by the caller; the router never guesses a host or copies an auth key
// between DCs. Calls are serialized by the owner (not thread-safe).
class DcRouter {
public:
    using Routes = std::map<std::int32_t, ConnectOptions>;
    DcRouter(Routes routes, std::int32_t initial_dc);
    DcRouter(const DcRouter&) = delete;
    DcRouter& operator=(const DcRouter&) = delete;

    std::int32_t active_dc() const noexcept { return active_dc_; }
    // Call only after observing successful account authorization, or when
    // explicitly reusing a known authorized session.
    void mark_authorized(std::int32_t dc);
    void clear_authorization(std::int32_t dc) noexcept { authorized_.erase(dc); }
    bool authorized(std::int32_t dc) const noexcept { return authorized_.contains(dc); }
    ConnectedClient& active_connection() { return connection(active_dc_); }

    template<class Request>
    typename Request::Result call(const Request& request) {
        bool file_route = false;
        std::int32_t final_dc = active_dc_;
        MtSession& initial = active_connection().session();
        auto result = call_migrating(initial, active_dc_, request,
            [&](MtSession& source, std::int32_t source_dc, Migration redirect) -> MtSession& {
                MtSession& target = resolve(source, source_dc, redirect);
                file_route = file_route || redirect.kind == MigrationKind::file;
                final_dc = redirect.dc_id;
                return target;
            });
        if constexpr (std::is_same_v<Request, fn::auth_logOut>) clear_authorization(final_dc);
        if (!file_route) active_dc_ = final_dc;
        return result;
    }

private:
    ConnectedClient& connection(std::int32_t dc);
    MtSession& resolve(MtSession& source, std::int32_t source_dc, Migration redirect);
    Routes routes_;
    std::map<std::int32_t, std::unique_ptr<ConnectedClient>> connections_;
    std::set<std::int32_t> authorized_;
    std::int32_t active_dc_;
};
} // namespace cppgram::mtproto::public_api
