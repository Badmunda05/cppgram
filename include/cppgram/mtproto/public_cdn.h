// SPDX-License-Identifier: MIT
#pragma once
#include "cppgram/mtproto/public_media.h"
#include <map>
#include <limits>

namespace cppgram::mtproto::public_api {

inline constexpr std::uint64_t cdn_max_size = std::uint64_t{1} << 36;
inline constexpr std::uint64_t cdn_request_size = 128 * 1024;
inline constexpr std::uint64_t cdn_max_hash_span = 1024 * 1024;

namespace cdn_detail {
using Hashes = std::vector<std::shared_ptr<tl::FileHash>>;
// A bounded table of non-overlapping, master-authenticated hash ranges.
// Only the master DC supplies hashes; CDN responses cannot populate it.
class HashTable {
public:
    explicit HashTable(std::uint64_t size) : size_(size) {}
    void add(const Hashes& batch) {
        require(batch.size() <= 8192, "too many CDN hashes in response");
        for (const auto& item : batch) {
            require(bool(item), "null CDN hash");
            const auto& h = std::get<ty::fileHash>(item->value);
            require(h.offset >= 0 && h.limit > 0 && h.hash.size()==32, "invalid CDN hash");
            auto start = static_cast<std::uint64_t>(h.offset);
            auto len = static_cast<std::uint64_t>(h.limit);
            require(start < size_ && len <= cdn_max_hash_span && len <= size_-start,
                    "CDN hash outside file");
            auto next = hashes_.lower_bound(start);
            if (next != hashes_.end() && next->first == start) {
                require(next->second.limit == h.limit && constant_time_equal(next->second.hash,h.hash),
                        "conflicting CDN hash");
                continue;
            }
            require(next==hashes_.end() || start+len<=next->first, "overlapping CDN hashes");
            if (next!=hashes_.begin()) {
                auto prev=std::prev(next);
                require(prev->first+static_cast<std::uint64_t>(prev->second.limit)<=start,
                        "overlapping CDN hashes");
            }
            require(hashes_.size()<8192, "CDN hash cache limit");
            hashes_.emplace_hint(next,start,h);
        }
    }
    const ty::fileHash* find(std::uint64_t offset) const {
        auto it=hashes_.find(offset);
        return it==hashes_.end()?nullptr:&it->second;
    }
    void discard_before(std::uint64_t offset) {
        hashes_.erase(hashes_.begin(),hashes_.lower_bound(offset));
    }
private:
    std::uint64_t size_;
    std::map<std::uint64_t,ty::fileHash> hashes_;
};

inline void output(std::ostream& out, const Bytes& bytes) {
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!out) throw std::runtime_error("download output write failed");
}
inline bool stale_token(const RpcError& e) {
    return e.code()==400 && (e.rpc_message()=="FILE_TOKEN_INVALID" || e.rpc_message()=="REQUEST_TOKEN_INVALID");
}

template<class Master>
void direct_remaining(Master& master, const std::shared_ptr<tl::InputFileLocation>& location,
                      std::uint64_t size, std::uint64_t offset, std::ostream& out) {
    while(offset<size) {
        const auto aligned=offset/upload_part_size*upload_part_size;
        fn::upload_getFile r; r.location=location; r.offset=static_cast<std::int64_t>(aligned);
        r.limit=static_cast<std::int32_t>(upload_part_size);
        auto result=master.call(r);
        auto* f=std::get_if<ty::upload_file>(&result.value);
        require(f && f->bytes.size()==std::min(size-aligned,upload_part_size), "invalid master download reply");
        const auto skip=static_cast<std::size_t>(offset-aligned);
        if (skip == 0) {
            output(out,f->bytes);
        } else {
            // Only the first fallback chunk can start inside an aligned part.
            out.write(reinterpret_cast<const char*>(f->bytes.data()+skip),
                      static_cast<std::streamsize>(f->bytes.size()-skip));
            if (!out) throw std::runtime_error("download output write failed");
        }
        offset=aligned+f->bytes.size();
    }
}

template<class Master,class Cdn>
void read_cdn(Master& master,Cdn& cdn,const ty::upload_fileCdnRedirect& redirect,
              std::uint64_t size,std::uint64_t& verified,std::ostream& out) {
    HashTable hashes(size);
    hashes.add(redirect.file_hashes);
    while(verified<size) {
        hashes.discard_before(verified);
        if (!hashes.find(verified)) {
            fn::upload_getCdnFileHashes r;
            r.file_token=redirect.file_token; r.offset=static_cast<std::int64_t>(verified);
            hashes.add(master.call(r));
        }
        const auto* found=hashes.find(verified);
        require(found!=nullptr,"missing CDN hash at next file offset");
        const auto h=*found; // stable even when reupload responses modify the table
        const auto end=verified+static_cast<std::uint64_t>(h.limit);
        Bytes plain; plain.reserve(static_cast<std::size_t>(h.limit));
        auto pos=verified;
        while(pos<end) {
            // Aligned power-of-two windows are always legal and never cross 1 MiB.
            const auto aligned=pos/cdn_request_size*cdn_request_size;
            fn::upload_getCdnFile r; r.file_token=redirect.file_token;
            r.offset=static_cast<std::int64_t>(aligned); r.limit=static_cast<std::int32_t>(cdn_request_size);
            auto response=cdn.call(r);
            unsigned retries=0;
            while (auto* needed=std::get_if<ty::upload_cdnFileReuploadNeeded>(&response.value)) {
                require(retries++<2 && !needed->request_token.empty() && needed->request_token.size()<=4096,
                        "invalid or repeated CDN reupload request");
                fn::upload_reuploadCdnFile rr; rr.file_token=redirect.file_token;
                rr.request_token=needed->request_token;
                hashes.add(master.call(rr));
                response=cdn.call(r);
            }
            const auto& encrypted=std::get<ty::upload_cdnFile>(response.value).bytes;
            require(encrypted.size()==std::min(size-aligned,cdn_request_size),"invalid CDN chunk length");
            const auto iv=cdn_counter_iv(redirect.encryption_iv,static_cast<std::int64_t>(aligned));
            const auto decoded=aes_ctr_crypt(encrypted,redirect.encryption_key,iv);
            auto first=static_cast<std::size_t>(pos-aligned);
            auto count=static_cast<std::size_t>(std::min(end-pos,aligned+decoded.size()-pos));
            require(count>0,"empty CDN chunk");
            plain.insert(plain.end(),decoded.begin()+first,decoded.begin()+first+count);
            pos+=count;
        }
        require(constant_time_equal(sha256(plain),h.hash),"CDN SHA-256 mismatch");
        output(out,plain);
        verified=end;
    }
}
} // namespace cdn_detail

// The master MUST be the authenticated file DC, not a router that silently
// changes DC. resolve_cdn(dc_id) returns a stable, dedicated CDN-only session
// with RSA keys authenticated against master help.getCdnConfig. It must not
// share account authorization, private init metadata, or update handlers.
// Never expose partially downloaded files; commit a temporary output on success.
template<class Master,class Resolver>
std::uint64_t download_file_cdn_counted(Master& master, Resolver&& resolve_cdn,
                       std::shared_ptr<tl::InputFileLocation> location,
                       std::uint64_t size, std::ostream& out) {
    require(location && size<=cdn_max_size,"invalid CDN download parameters");
    if (!size) return 0;
    fn::upload_getFile first;
    first.location=location; first.limit=static_cast<std::int32_t>(upload_part_size);
    first.cdn_supported=true;
    auto result=master.call(first);
    if (auto* f=std::get_if<ty::upload_file>(&result.value)) {
        require(f->bytes.size()==std::min(size,upload_part_size),"invalid master download reply");
        cdn_detail::output(out,f->bytes);
        cdn_detail::direct_remaining(master,location,size,f->bytes.size(),out);
        return 0;
    }
    const auto& redirect=std::get<ty::upload_fileCdnRedirect>(result.value);
    require(redirect.dc_id>0 && !redirect.file_token.empty() && redirect.file_token.size()<=4096 &&
            redirect.encryption_key.size()==32 && redirect.encryption_iv.size()==16,
            "invalid CDN redirect");
    std::uint64_t verified=0;
    // Resolve outside the token fallback handler: connection/auth failures
    // must never be mistaken for an expired file token.
    auto& cdn=resolve_cdn(redirect.dc_id);
    try {
        cdn_detail::read_cdn(master,cdn,redirect,size,verified,out);
    } catch(const RpcError& e) {
        if(!cdn_detail::stale_token(e)) throw;
        cdn_detail::direct_remaining(master,location,size,verified,out);
    }
    return verified;
}

template<class Master,class Resolver>
void download_file_cdn(Master& master, Resolver&& resolve_cdn,
                       std::shared_ptr<tl::InputFileLocation> location,
                       std::uint64_t size, std::ostream& out) {
    (void)download_file_cdn_counted(master, resolve_cdn, location, size, out);
}
} // namespace cppgram::mtproto::public_api
