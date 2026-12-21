// SPDX-License-Identifier: MIT
#pragma once
#include "cppgram/mtproto/schema/api.h"
#include <stdexcept>
#include <string>

namespace cppgram::mtproto {
inline constexpr std::int32_t public_api_layer = 233;

struct PublicConnectionOptions {
    std::int32_t api_id = 0;
    std::string device_model = "CppGram";
    std::string system_version = "Unknown";
    std::string app_version = "2.0.0";
    std::string system_lang_code = "en";
    std::string lang_code = "en";
};

using PublicInitRequest = tl::functions::invokeWithLayer<
    tl::functions::initConnection<tl::functions::help_getConfig>>;

inline PublicInitRequest public_init_request(const PublicConnectionOptions& options) {
    if (options.api_id <= 0) {
        throw std::invalid_argument("public Layer 233 requires a positive API ID");
    }
    PublicInitRequest request{};
    request.layer = public_api_layer;
    request.query.api_id = options.api_id;
    request.query.device_model = options.device_model;
    request.query.system_version = options.system_version;
    request.query.app_version = options.app_version;
    request.query.system_lang_code = options.system_lang_code;
    request.query.lang_code = options.lang_code;
    return request;
}

class MtSession;
tl::Config initialize_public_session(MtSession& session, const PublicConnectionOptions& options);

// Session can be MtSession or a test double implementing typed call().
template<class Session>
tl::Config initialize_public_session(Session& session, const PublicConnectionOptions& options) {
    return session.call(public_init_request(options));
}
} // namespace cppgram::mtproto
