// SPDX-License-Identifier: MIT
#pragma once
#include "cppgram/connection_pool.hpp"
#include "cppgram/mtproto/public_cdn_session.h"
#include "cppgram/mtproto/connection.h"
#include <optional>

namespace cppgram::mtproto::public_api {

// The authenticated master must outlive this pool. Use serially on its owner
// thread. Only CDN sessions are cached. All file state stays local to a call.
namespace cdn_detail {
template<class Master, class MediaSession>
class DownloadPool {
    using Pool = cppgram::DcConnectionPool<MediaSession>;
    struct Reader {
        typename Pool::Lease lease;
        bool first = true;

        tl::upload_CdnFile call(const fn::upload_getCdnFile& request) {
            // CdnSession drops a failed transport before rethrowing. Only the
            // first idempotent read of a reused session may reconnect once.
            const bool retry = std::exchange(first, false) && lease.reused();
            try {
                return lease->call(request);
            } catch (const ProxyError&) {
                throw;
            } catch (const ConnectionError&) {
                if (!retry) throw;
                return lease->call(request);
            }
        }
    };
    Master& master_;
    Pool pool_;
public:
    DownloadPool(Master& master, std::int32_t api_id,
                 PoolOptions options = {}, int timeout_ms = 10000)
        : master_(master), pool_([&master, api_id, timeout_ms](std::int32_t dc) {
              return std::make_unique<MediaSession>(master, dc, api_id, timeout_ms);
          }, options) {
        if (api_id <= 0 || timeout_ms <= 0) throw std::invalid_argument("invalid CDN session settings");
    }

    void download(std::shared_ptr<tl::InputFileLocation> location, std::uint64_t size, std::ostream& out) {
        pool_.prune();
        std::optional<Reader> reader;
        download_file_cdn(master_, [&](int dc) -> Reader& {
            return reader.emplace(Reader{pool_.acquire(dc)});
        }, std::move(location), size, out);
    }
    std::size_t prune() { return pool_.prune(); }
    std::size_t close_idle() { return pool_.close_idle(); }
    [[nodiscard]] PoolStatus status() const { return pool_.status(); }
};
} // namespace cdn_detail

using CdnDownloadPool = cdn_detail::DownloadPool<MtSession, CdnSession>;
} // namespace cppgram::mtproto::public_api
