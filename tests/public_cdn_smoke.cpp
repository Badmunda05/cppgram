// SPDX-License-Identifier: MIT
#include "cppgram/mtproto/public_cdn_pool.h"
#include "connection_pool_test.hpp"
#include <iostream>
#include <sstream>

using namespace cppgram::mtproto;
namespace api=cppgram::mtproto::public_api;
namespace ty=cppgram::mtproto::tl::types;
namespace fn=cppgram::mtproto::tl::functions;

void check(bool v,const char* msg) { if(!v) throw std::runtime_error(msg); }
template<class F> void rejects(F&& f) {
    bool failed=false; try {f();} catch(const std::exception&) {failed=true;}
    check(failed,"expected rejection");
}
struct Fixture {
    Bytes data, key=Bytes(32,0x42), iv=Bytes(16,0x23), token{7,8};
    std::uint64_t split=130003;
    bool direct=false, bad_hash=false, missing=false, overlap=false, wrong_key=false;
    bool reupload=true, repeated=false, stale=false, corrupt=false, short_reply=false;
    int fetch=0, hash_calls=0, reuploads=0, cdn_calls=0;
    Fixture() : data(270123) {
        for(std::size_t i=0;i<data.size();++i) data[i]=static_cast<std::uint8_t>(i*19+i/31);
    }
    std::shared_ptr<tl::FileHash> hash(std::uint64_t offset,std::uint64_t len) {
        ty::fileHash h; h.offset=static_cast<std::int64_t>(offset); h.limit=static_cast<int>(len);
        h.hash=sha256(Bytes(data.begin()+offset,data.begin()+offset+len));
        if(bad_hash && offset==0) h.hash[0]^=1;
        return api::box<tl::FileHash>(std::move(h));
    }
};
struct Master {
    Fixture& f;
    fn::upload_getFile::Result call(const fn::upload_getFile& r) {
        check(r.location && r.limit==api::upload_part_size,"master request");
        ++f.fetch;
        if(r.cdn_supported && !f.direct) {
            check(r.offset==0,"redirect offset");
            ty::upload_fileCdnRedirect d; d.dc_id=9; d.file_token=f.token;
            d.encryption_key=f.wrong_key?Bytes(31,0):f.key; d.encryption_iv=f.iv;
            d.file_hashes={f.hash(0,f.split)};
            if(f.overlap) d.file_hashes.push_back(f.hash(1,100));
            return tl::upload_File{std::move(d)};
        }
        check(r.offset>=0 && std::uint64_t(r.offset)<f.data.size() &&
              r.offset%api::upload_part_size==0,"aligned master request");
        ty::upload_file file;
        file.bytes.assign(f.data.begin()+r.offset,f.data.begin()+std::min<std::uint64_t>(r.offset+r.limit,f.data.size()));
        return tl::upload_File{std::move(file)};
    }
    fn::upload_getCdnFileHashes::Result call(const fn::upload_getCdnFileHashes& r) {
        check(r.file_token==f.token && std::uint64_t(r.offset)==f.split,"master hash request");
        ++f.hash_calls;
        if(f.missing) return {};
        return {f.hash(f.split,f.data.size()-f.split)};
    }
    fn::upload_reuploadCdnFile::Result call(const fn::upload_reuploadCdnFile& r) {
        check(r.file_token==f.token && r.request_token==Bytes{3},"master reupload request");
        ++f.reuploads; return {f.hash(0,f.split)};
    }
};
struct Cdn {
    Fixture& f;
    fn::upload_getCdnFile::Result call(const fn::upload_getCdnFile& r) {
        ++f.cdn_calls;
        check(r.file_token==f.token && r.limit==api::cdn_request_size && r.offset>=0 &&
              r.offset%4096==0 && (r.offset/1048576)==((r.offset+r.limit-1)/1048576),"CDN request");
        if(f.repeated || (f.reupload && f.cdn_calls==1)) return tl::upload_CdnFile{ty::upload_cdnFileReuploadNeeded{{3}}};
        if(f.stale && f.hash_calls) throw RpcError(400,"FILE_TOKEN_INVALID");
        auto end=std::min<std::uint64_t>(r.offset+r.limit,f.data.size());
        // Independent whole-file encryption fixture, then slice ciphertext:
        // tests production random-access CTR counter calculation.
        Bytes iv=f.iv; std::fill(iv.end()-4,iv.end(),0);
        const auto all=aes_ctr_crypt(f.data,f.key,iv);
        ty::upload_cdnFile reply; reply.bytes.assign(all.begin()+r.offset,all.begin()+end);
        if(f.corrupt) reply.bytes[0]^=1;
        if(f.short_reply) reply.bytes.pop_back();
        return tl::upload_CdnFile{std::move(reply)};
    }
};
void run(Fixture& f,std::ostringstream& out) {
    Master master{f}; Cdn cdn{f};
    auto verified = api::download_file_cdn_counted(master,[&](int dc)->Cdn&{check(dc==9,"CDN DC");return cdn;},
        api::document_location(42,17,{1}),f.data.size(),out);
    check(verified == (f.direct ? 0 : f.stale ? f.split : f.data.size()), "verified CDN byte count");
}
struct PoolCdn : Cdn {
    static inline int created = 0;
    static inline int failures = 0;
    PoolCdn(Master& master, int dc, int, int) : Cdn{master.f} {
        check(dc == 9, "unexpected pool DC");
        ++created;
    }
    tl::upload_CdnFile call(const fn::upload_getCdnFile& request) {
        if (failures > 0) {
            --failures;
            throw ConnectionError("simulated disconnect");
        }
        return Cdn::call(request);
    }
};
void pooled_downloads() {
    Fixture f;
    Master master{f};
    api::cdn_detail::DownloadPool<Master, PoolCdn> pool(master, 1);
    auto download = [&] {
        std::ostringstream out;
        pool.download(api::document_location(42,17,{1}), f.data.size(), out);
        check(out.str() == std::string(f.data.begin(), f.data.end()), "pooled download mismatch");
    };
    f.direct = true;
    download();
    check(PoolCdn::created == 0, "direct download opened a CDN connection");
    f.direct = false;
    download();
    PoolCdn::failures = 1;
    download();
    check(PoolCdn::created == 1 && pool.status().idle == 1, "CDN reuse");
    PoolCdn::failures = 2;
    rejects(download);
    check(PoolCdn::failures == 0 && pool.status().idle == 0, "CDN retry limit");
    download();
    check(PoolCdn::created == 2 && pool.close_idle() == 1, "CDN replacement");
}
int main() {
    pool_checks::run();
    pooled_downloads();
    // NIST AES-256-CTR first-block known answer.
    auto hex=[](std::string_view s){Bytes b; for(std::size_t i=0;i<s.size();i+=2) b.push_back(static_cast<std::uint8_t>(std::stoi(std::string(s.substr(i,2)),nullptr,16)));return b;};
    check(aes_ctr_crypt(hex("6bc1bee22e409f96e93d7e117393172a"),
        hex("603deb1015ca71be2b73aef0857d77811f352c073b6108d72d9810a30914dff4"),
        hex("f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff"))==hex("601ec313775789a5b7a7f504bbf3d228"),"CTR vector");
    check(sha256(Bytes{'a','b','c'})==hex("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"),"SHA vector");
    check(cdn_counter_iv(Bytes(16,0xff),4096)==hex("ffffffffffffffffffffffff00000100"),"counter endian");
    rejects([]{cdn_counter_iv(Bytes(16),std::int64_t{1}<<36);});
    for(int mode=0;mode<12;++mode) {
        Fixture f; std::ostringstream out;
        if(mode==1) f.direct=true;
        if(mode==2) f.stale=true;
        if(mode==3) f.bad_hash=true;
        if(mode==4) f.missing=true;
        if(mode==5) f.overlap=true;
        if(mode==6) f.wrong_key=true;
        if(mode==7) f.corrupt=true;
        if(mode==8) f.short_reply=true;
        if(mode==9) f.repeated=true;
        if(mode>=10) {
            f.data.resize(1300123);
            for(std::size_t i=0;i<f.data.size();++i) f.data[i]=static_cast<std::uint8_t>(i*19+i/31);
            f.split=524303;
            if(mode==11) f.direct=true;
        }
        if(mode<3 || mode>=10) {
            run(f,out);
            check(out.str()==std::string(f.data.begin(),f.data.end()),"download mismatch");
            if(mode==0) check(f.hash_calls==1 && f.reuploads==1,"routing flow");
            if(mode==1 || mode==11) check(f.cdn_calls==0,"direct routed to CDN");
            if(mode==2) check(f.fetch==2,"token fallback");
        } else {
            rejects([&]{run(f,out);});
            check(out.str().size()==(mode==4?f.split:0),"unverified output");
        }
    }
    std::cout<<"CDN offline tests PASS: AES/SHA vectors, unaligned hash ranges, reupload, master hashes, direct/fallback, tamper/invalid responses, retry cap\n";
}
