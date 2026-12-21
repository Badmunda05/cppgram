// SPDX-License-Identifier: MIT
#pragma once
#include "cppgram/mtproto/public_client.h"
#include <charconv>
#include <set>
#include <string_view>

namespace cppgram::mtproto::public_api {
enum class MigrationKind { phone, network, user, file };
struct Migration { MigrationKind kind; std::int32_t dc_id; };

inline std::optional<Migration> migration_from_error(const RpcError& error) {
    if (error.code() != 303) return std::nullopt;
    const std::string_view name = error.rpc_message();
    struct Prefix { std::string_view text; MigrationKind kind; };
    constexpr Prefix prefixes[] = {{"PHONE_MIGRATE_", MigrationKind::phone},
        {"NETWORK_MIGRATE_", MigrationKind::network}, {"USER_MIGRATE_", MigrationKind::user},
        {"FILE_MIGRATE_", MigrationKind::file}};
    for (const auto& p : prefixes) {
        if (!name.starts_with(p.text)) continue;
        const auto tail = name.substr(p.text.size());
        std::int32_t id{};
        auto [ptr, ec] = std::from_chars(tail.data(), tail.data() + tail.size(), id);
        if (ec == std::errc{} && ptr == tail.data() + tail.size() && id > 0)
            return Migration{p.kind, id};
    }
    return std::nullopt;
}

// Resolver owns and initializes sessions and knows whether authorization
// transfer is appropriate. Retry ONLY explicit recognized 303 redirects.
// Do not replay on connection errors, timeouts or arbitrary RPC errors.
template<class Session, class Request, class Resolver>
typename Request::Result call_migrating(Session& initial, std::int32_t initial_dc,
    const Request& request, Resolver&& resolve, unsigned max_hops = 3) {
    require(initial_dc > 0 && max_hops <= 10, "invalid migration limits");
    Session* current = &initial;
    std::int32_t dc = initial_dc;
    std::set<std::int32_t> visited{dc};
    unsigned hops = 0;
    for (;;) {
        try {
            return current->call(request);
        } catch (const RpcError& e) {
            auto migration = migration_from_error(e);
            if (!migration || hops >= max_hops || visited.contains(migration->dc_id)) throw;
            ++hops;
            visited.insert(migration->dc_id);
            current = &resolve(*current, dc, *migration); // returns stable Session&
            dc = migration->dc_id;
        }
    }
}

// Caller must supply two initialized sessions for different DCs; only use
// for an already authorized account and a newly authorized-keyed target.
template<class Source, class Target>
tl::auth_Authorization transfer_authorization(Source& source, Target& target, std::int32_t target_dc) {
    require(target_dc > 0, "invalid target DC");
    fn::auth_exportAuthorization export_request; export_request.dc_id = target_dc;
    auto exported = source.call(export_request);
    auto& authorization = std::get<ty::auth_exportedAuthorization>(exported.value);
    if (authorization.bytes.empty()) throw std::runtime_error("empty authorization transfer token");
    fn::auth_importAuthorization import_request;
    import_request.id = authorization.id; import_request.bytes = std::move(authorization.bytes);
    return target.call(import_request);
}
} // namespace cppgram::mtproto::public_api
