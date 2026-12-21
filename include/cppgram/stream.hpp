// SPDX-License-Identifier: MIT
// CppGram stable public header — Streaming media download.
//
// StreamDownload provides a C++20 input-iterator-based interface for
// downloading large Telegram files in chunks, without buffering the entire
// file in memory.
//
// Independent design — Telethon's iter_download is an async generator.
// CppGram's StreamDownload is synchronous, using the same LazyRange<Chunk>
// pattern as the pagination layer. No source copied.
//
// Usage:
//   auto stream = client.stream_download(file_ref);
//   for (auto& chunk : stream) {
//       out_file.write(chunk.data(), chunk.size());
//   }
//
//   // Write straight to a file:
//   client.download_to_file(file_ref, "/tmp/photo.jpg");
#pragma once

#include <cstdint>
#include <cstring>
#include <functional>
#include <iterator>
#include <string>
#include <vector>

namespace cppgram {

class Client;

// ---------------------------------------------------------------------------
// DownloadChunk — one fetched slice of a remote file.
// ---------------------------------------------------------------------------
struct DownloadChunk {
    std::vector<std::uint8_t> bytes;

    const std::uint8_t* data()  const noexcept { return bytes.data(); }
    std::size_t         size()  const noexcept { return bytes.size(); }
    bool                empty() const noexcept { return bytes.empty(); }

    /// True when this is the final chunk (EOF).
    bool is_last = false;
};

// ---------------------------------------------------------------------------
// FileRef — a reference to a downloadable Telegram file.
// Filled from a Message's MediaInfo by Client::file_ref_from().
// ---------------------------------------------------------------------------
struct FileRef {
    std::int64_t  volume_id  = 0;
    std::int64_t  local_id   = 0;
    std::int64_t  secret     = 0;
    std::string   file_reference; ///< Binary opaque token (may be re-fetched).
    std::int64_t  access_hash = 0;
    std::int64_t  id          = 0;
    std::int32_t  dc_id       = 0;
    std::int64_t  file_size   = 0; ///< Total size in bytes; 0 if unknown.
    std::string   mime_type;
    bool is_photo = false;
    std::string thumb_size;


    bool valid() const noexcept { return dc_id != 0 && (id != 0 || volume_id != 0); }
};

// ---------------------------------------------------------------------------
// StreamDownload — lazy chunk iterator for a file download.
// ---------------------------------------------------------------------------
class StreamDownload {
public:
    static constexpr std::size_t kDefaultChunkSize = 512 * 1024; ///< 512 KiB.

    // Fetcher: given `offset_bytes`, returns the next DownloadChunk.
    using Fetcher = std::function<DownloadChunk(std::int64_t offset)>;

    explicit StreamDownload(Fetcher fetcher,
                            std::int64_t total_size = 0,
                            std::size_t chunk_size = kDefaultChunkSize);

    // -------------------------------------------------------------------------
    // Input iterator
    // -------------------------------------------------------------------------
    class Iterator {
    public:
        using iterator_category = std::input_iterator_tag;
        using value_type        = DownloadChunk;
        using difference_type   = std::ptrdiff_t;
        using pointer           = const DownloadChunk*;
        using reference         = const DownloadChunk&;

        Iterator() = default;                      ///< End sentinel.
        explicit Iterator(StreamDownload* owner);  ///< Begin.

        const DownloadChunk& operator*()  const noexcept { return current_; }
        const DownloadChunk* operator->() const noexcept { return &current_; }

        Iterator& operator++();     ///< Fetch next chunk.
        void      operator++(int) { ++(*this); }

        bool operator==(const Iterator& rhs) const noexcept { return done_ == rhs.done_; }
        bool operator!=(const Iterator& rhs) const noexcept { return !(*this == rhs); }

    private:
        StreamDownload* owner_   = nullptr;
        DownloadChunk   current_;
        bool            done_    = true;
        std::int64_t    offset_  = 0;

        void fetch_next();
    };

    Iterator begin();
    Iterator end() { return Iterator{}; }

    // -------------------------------------------------------------------------
    // Convenience helpers
    // -------------------------------------------------------------------------

    /// Download everything into a single byte vector.
    std::vector<std::uint8_t> read_all();

    /// Total file size (0 if Telegram did not report it).
    std::int64_t total_size() const noexcept { return total_size_; }

    /// The chunk size used for each upload.getFile call.
    std::size_t chunk_size() const noexcept { return chunk_size_; }

private:
    Fetcher      fetcher_;
    std::int64_t total_size_;
    std::size_t  chunk_size_;
};

} // namespace cppgram
