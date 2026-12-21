// SPDX-License-Identifier: MIT
#include "cppgram/mtproto/public_cdn_session.h"
#include <arpa/inet.h>
#include <span>
#include <string_view>

namespace cppgram::mtproto::public_api {
namespace {
using View=std::span<const std::uint8_t>;
class Der {
public:
    explicit Der(View bytes): bytes_(bytes) {}
    View read(std::uint8_t tag) {
        require(bytes_.size()>=2 && bytes_[0]==tag,"invalid RSA DER tag");
        std::size_t n=bytes_[1], header=2;
        if(n&128) {
            auto octets=n&127;
            require(octets>0 && octets<=2 && bytes_.size()>=2+octets && bytes_[2]!=0,"invalid RSA DER length");
            n=0; for(std::size_t i=0;i<octets;++i) n=(n<<8)|bytes_[header++];
            require(n>=128,"noncanonical RSA DER length");
        }
        require(n<=bytes_.size()-header,"truncated RSA DER");
        auto result=bytes_.subspan(header,n); bytes_=bytes_.subspan(header+n); return result;
    }
    bool empty() const {return bytes_.empty();}
private: View bytes_;
};
Bytes positive_integer(Der& der) {
    auto v=der.read(2);
    require(!v.empty() && !(v.front()&128),"negative or empty RSA integer");
    if(v.size()>1 && v.front()==0) {
        require(v[1]&128,"noncanonical RSA integer");v=v.subspan(1);
    }
    return Bytes(v.begin(),v.end());
}
Bytes decode_pem(std::string_view pem, bool& spki) {
    require(pem.size()<=4096,"oversized CDN PEM");
    constexpr std::string_view pkcs1="-----BEGIN RSA PUBLIC KEY-----", spki_header="-----BEGIN PUBLIC KEY-----";
    constexpr std::string_view ws=" \t\r\n";
    auto start=pem.find_first_not_of(ws); require(start!=pem.npos,"empty CDN PEM");
    pem.remove_prefix(start);spki=pem.starts_with(spki_header);
    auto head=spki?spki_header:pkcs1;
    auto tail=spki?std::string_view("-----END PUBLIC KEY-----"):std::string_view("-----END RSA PUBLIC KEY-----");
    require(pem.starts_with(head),"invalid CDN PEM header");pem.remove_prefix(head.size());
    auto end=pem.find(tail);require(end!=pem.npos,"invalid CDN PEM footer");
    require(pem.substr(end+tail.size()).find_first_not_of(ws)==pem.npos,"extra CDN PEM data");
    std::string clean;for(char c:pem.substr(0,end)) if(ws.find(c)==ws.npos) clean.push_back(c);
    require(!clean.empty() && clean.size()%4==0,"invalid PEM base64 length");
    constexpr std::string_view alphabet="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    Bytes out;
    for(std::size_t i=0;i<clean.size();i+=4) {
        std::uint32_t value=0; unsigned pads=0;
        for(unsigned j=0;j<4;++j) {
            char c=clean[i+j];value<<=6;
            if(c=='=') {require(i+4==clean.size() && j>=2,"invalid PEM padding");++pads;}
            else {auto v=alphabet.find(c);require(!pads && v!=alphabet.npos,"invalid PEM base64");value|=static_cast<unsigned>(v);}
        }
        require(pads<=2 && (!pads || !(value & (pads==1?0xffu:0xffffu))),"noncanonical PEM padding");
        out.push_back(static_cast<std::uint8_t>(value>>16));
        if(pads<2)out.push_back(static_cast<std::uint8_t>(value>>8));
        if(!pads)out.push_back(static_cast<std::uint8_t>(value));
    }
    return out;
}
class Plain final:public PlainChannel {
public: explicit Plain(Connection& c): c_(c) {}
    void send_plain(const Bytes& b) override {c_.send_packet(b);}
    Bytes receive_plain() override {return c_.receive_packet();}
private: Connection& c_;
};
} // namespace
RsaPublicKey parse_cdn_rsa_key(std::string_view pem) {
    bool spki=false; auto data=decode_pem(pem,spki); Der outer(data);
    auto sequence=outer.read(0x30);require(outer.empty(),"trailing RSA DER");
    if(spki) {
        Der wrapper(sequence); auto algorithm=wrapper.read(0x30);
        constexpr std::uint8_t rsa_algo[]={0x06,0x09,0x2a,0x86,0x48,0x86,0xf7,0x0d,0x01,0x01,0x01,0x05,0x00};
        require(std::ranges::equal(algorithm,rsa_algo),"non-RSA public key");
        auto bit=wrapper.read(3);require(wrapper.empty() && !bit.empty() && bit[0]==0,"invalid RSA bit string");
        Der nested(bit.subspan(1));sequence=nested.read(0x30);require(nested.empty(),"extra RSA public key bytes");
    }
    Der key(sequence); RsaPublicKey result{positive_integer(key),positive_integer(key)};
    require(key.empty() && result.modulus.size()==256 && (result.modulus.front()&128) &&
            (result.modulus.back()&1) && !result.exponent.empty() && result.exponent.size()<=4 &&
            (result.exponent.back()&1),"invalid CDN RSA parameters");
    std::uint32_t e=0;for(auto b:result.exponent)e=(e<<8)|b;require(e>=3,"invalid CDN RSA exponent");
    return result;
}
CdnEndpoint select_cdn_endpoint(const tl::Config& config,const tl::CdnConfig& key_config,std::int32_t dc) {
    require(dc>0,"invalid CDN DC");
    CdnEndpoint endpoint;
    const auto& cfg=std::get<ty::config>(config.value);
    for(const auto& ptr:cfg.dc_options) {
        if(!ptr)continue;
        const auto& opt=std::get<ty::dcOption>(ptr->value);
        in_addr ip{};
        if(opt.id==dc && opt.cdn && !opt.ipv6 && !opt.secret && opt.port>0 && opt.port<=65535 &&
            ::inet_pton(AF_INET,opt.ip_address.c_str(),&ip)==1) {
            endpoint.host=opt.ip_address;endpoint.port=static_cast<std::uint16_t>(opt.port);break;
        }
    }
    require(!endpoint.host.empty(),"no supported direct IPv4 CDN endpoint");
    const auto& keys=std::get<ty::cdnConfig>(key_config.value);
    for(const auto& ptr:keys.public_keys) {
        require(bool(ptr),"null CDN key");
        const auto& key=std::get<ty::cdnPublicKey>(ptr->value);
        if(key.dc_id==dc) {
            require(endpoint.keys.size()<32,"too many CDN keys");
            endpoint.keys.push_back(parse_cdn_rsa_key(key.public_key));
        }
    }
    require(!endpoint.keys.empty(),"no authenticated keys for CDN DC");
    return endpoint;
}
CdnSession::CdnSession(MtSession& master,std::int32_t dc,std::int32_t api_id,int timeout_ms)
    :master_(master),dc_(dc),api_id_(api_id),timeout_ms_(timeout_ms) {
    require(dc>0 && api_id>0 && timeout_ms>0,"invalid CDN session options");
}
void CdnSession::reconnect() {
    session_.reset();connection_.reset();initialized_=false;
    auto config=master_.call(fn::help_getConfig{});
    auto keys=master_.call(fn::help_getCdnConfig{});
    auto endpoint=select_cdn_endpoint(config,keys,dc_);
    auto conn=std::make_unique<Connection>();
    conn->set_connect_timeout(timeout_ms_);conn->connect(endpoint.host,endpoint.port);
    conn->set_receive_timeout(timeout_ms_);
    Plain plain(*conn);
    auto auth=create_auth_key(plain,HandshakeOptions{dc_,endpoint.keys});
    SessionData data;data.dc_id=dc_;data.auth_key=std::move(auth.auth_key);
    data.server_salt=auth.server_salt;data.time_offset=auth.time_offset;
    auto session=std::make_unique<MtSession>(*conn,std::move(data),false);
    session->set_request_timeout(std::chrono::milliseconds(timeout_ms_));
    connection_=std::move(conn);session_=std::move(session);
}
tl::upload_CdnFile CdnSession::call(const fn::upload_getCdnFile& request) {
    for(unsigned attempt=0;;++attempt) {
        if(!session_)reconnect();
        try {
            if(!initialized_) {
                auto result=session_->call(cdn_init_request(api_id_,request));initialized_=true;return result;
            }
            return session_->call(request);
        } catch(const TransportCodeError& e) {
            session_.reset();connection_.reset();initialized_=false;
            if(e.code()!=404 || attempt!=0)throw;
        } catch(...) {
            session_.reset();connection_.reset();initialized_=false;throw;
        }
    }
}
void download_file_authenticated_cdn(MtSession& master,std::int32_t api_id,
    std::shared_ptr<tl::InputFileLocation> location,std::uint64_t size,std::ostream& out) {
    std::unique_ptr<CdnSession> cdn;
    download_file_cdn(master,[&](int dc)->CdnSession& {
        cdn=std::make_unique<CdnSession>(master,dc,api_id);return *cdn;
    },std::move(location),size,out);
}
} // namespace cppgram::mtproto::public_api
