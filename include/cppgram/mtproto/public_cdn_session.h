// SPDX-License-Identifier: MIT
#pragma once
#include "cppgram/mtproto/public_cdn.h"

namespace cppgram::mtproto::public_api {
struct CdnEndpoint {
    std::string host;
    std::uint16_t port{};
    std::vector<RsaPublicKey> keys;
};
// Accepts canonical PEM RSA PUBLIC KEY or PUBLIC KEY (RSA SPKI), 2048-bit RSA.
RsaPublicKey parse_cdn_rsa_key(std::string_view pem);
CdnEndpoint select_cdn_endpoint(const tl::Config&, const tl::CdnConfig&, std::int32_t dc);
using CdnInitRequest = fn::invokeWithLayer<fn::initConnection<fn::upload_getCdnFile>>;
inline CdnInitRequest cdn_init_request(std::int32_t api_id, const fn::upload_getCdnFile& query) {
    require(api_id>0,"invalid CDN API ID");
    CdnInitRequest r; r.layer=public_api_layer;
    r.query.api_id=api_id; r.query.device_model="CppGram";
    r.query.system_version="Unknown"; r.query.app_version="2.0.0";
    r.query.system_lang_code="en"; r.query.lang_code="en"; r.query.query=query;
    return r;
}
// Owns a separate fresh auth key, never exports/imports user authorization.
// Master must be authenticated and outlive this object. Serialized use only.
class CdnSession {
public:
    CdnSession(MtSession& master, std::int32_t dc, std::int32_t api_id, int timeout_ms=10000);
    CdnSession(const CdnSession&)=delete;
    CdnSession& operator=(const CdnSession&)=delete;
    tl::upload_CdnFile call(const fn::upload_getCdnFile&);
private:
    void reconnect();
    MtSession& master_;
    std::int32_t dc_,api_id_;
    int timeout_ms_;
    std::unique_ptr<Connection> connection_;
    std::unique_ptr<MtSession> session_;
    bool initialized_=false;
};
// Convenience: owns one CDN session for the download and preserves
// the exact same master session for hashes, reupload and fallback.
void download_file_authenticated_cdn(MtSession& master,std::int32_t api_id,
    std::shared_ptr<tl::InputFileLocation> location,std::uint64_t size,std::ostream& out);
} // namespace cppgram::mtproto::public_api
