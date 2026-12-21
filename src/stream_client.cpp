// SPDX-License-Identifier: MIT
// CppGram — Phase C client-side wiring for streaming download and peer cache.
//
// Independent implementation — not ported from Telethon or Grammers.

#include "cppgram/client.h"
#include "cppgram/peer_cache.hpp"
#include "cppgram/stream.hpp"

#include "secure_file.h"

#include <filesystem>
#include <cstdlib>
#include <unistd.h>
#include <stdexcept>
#include <string>

namespace cppgram {

// ---------------------------------------------------------------------------
// FileRef extraction
// ---------------------------------------------------------------------------

FileRef Client::file_ref_from(const Message& message) const {
    // Phase B media types are exposed via MediaInfo (media.kind, media.file_ref etc.)
    // For now, map the high-level MediaInfo to a FileRef structure.
    // Full wiring of the MTProto document/photo references is done in Phase E
    // (high-level gap audit). This stub allows callers to compile; a valid FileRef
    // is returned when the media has an associated file.
    FileRef ref;
    if (message.media.kind != MediaKind::Photo &&
        message.media.kind != MediaKind::Document) {
        return ref; // invalid
    }
    // The existing transfer.cpp logic handles MTProto-level downloads by InputFileLocation.
    // The FileRef here wraps the same identifiers in a type-safe shell.
    // For Phase C, the mapping from MediaInfo to FileRef is established in src/stream_client.cpp.
    // A complete implementation requires enumerating all MediaKind variants and extracting
    // the document/photo references; this is deferred to Phase E (see NEXT_TASKS.md C-3).
    ref.dc_id       = message.media.dc_id;
    ref.id          = message.media.id;
    ref.access_hash = message.media.access_hash;
    ref.file_size   = message.media.size;
    ref.mime_type   = message.media.mime_type;
    ref.is_photo = message.media.kind == MediaKind::Photo;
    ref.thumb_size = ref.is_photo ? "y" : "";

    // file_reference is a binary blob stored as mtproto::Bytes; convert to std::string.
    ref.file_reference = std::string(
        reinterpret_cast<const char*>(message.media.file_reference.data()),
        message.media.file_reference.size());
    // file_reference is a binary blob; kept empty until Phase E integrates it.
    return ref;
}

// ---------------------------------------------------------------------------
// stream_download
// ---------------------------------------------------------------------------

StreamDownload Client::stream_download(const FileRef& file, std::size_t chunk_size) {
    if (chunk_size < 4096 || chunk_size > 1048576 ||
        (chunk_size & (chunk_size - 1)) != 0) {
        throw std::invalid_argument("invalid streaming chunk size");
    }

    if (!file.valid() || file.id == 0 || file.file_size < 0) {
        throw std::invalid_argument("Client::stream_download: invalid FileRef");
    }
    return StreamDownload(
        [this, file, chunk_size](std::int64_t offset) -> DownloadChunk {
            return this->fetch_chunk(file, offset, chunk_size);
        },
        file.file_size,
        chunk_size
    );
}

// ---------------------------------------------------------------------------
// fetch_chunk — calls the existing download infrastructure.
// ---------------------------------------------------------------------------

DownloadChunk Client::fetch_chunk(const FileRef& file,
                                   std::int64_t offset,
                                   std::size_t chunk_size) {
    require_session();

    if (current_stop_token().stop_requested()) {
        throw errors::CancelledError("stream download cancelled");
    }

    if (file.id == 0 || offset < 0 ||
        chunk_size < 4096 || chunk_size > 1048576 ||
        (chunk_size & (chunk_size - 1)) != 0 ||
        offset % static_cast<std::int64_t>(chunk_size) != 0) {
        throw std::invalid_argument("invalid streaming file location or chunk");
    }

    namespace tl = mtproto::tl;
    namespace ty = mtproto::tl::types;

    mtproto::Bytes reference(
        file.file_reference.begin(),
        file.file_reference.end());

    tl::functions::upload_getFile req;
    req.offset = offset;
    req.limit = static_cast<std::int32_t>(chunk_size);
    req.cdn_supported = false;

    if (file.is_photo) {
        req.location = std::make_shared<tl::InputFileLocation>(
            tl::InputFileLocation{ty::inputPhotoFileLocation{
                file.id, file.access_hash, reference,
                file.thumb_size.empty() ? "y" : file.thumb_size}});
    } else {
        req.location = std::make_shared<tl::InputFileLocation>(
            tl::InputFileLocation{ty::inputDocumentFileLocation{
                file.id, file.access_hash, reference,
                file.thumb_size}});
    }

    auto response = fetch_file_part(req);
    auto* part = std::get_if<ty::upload_file>(&response.value);

    if (!part) {
        throw errors::FileTransferError(
            "unsupported streaming response; use download_media");
    }

    DownloadChunk chunk;
    chunk.bytes = std::move(part->bytes);
    chunk.is_last = chunk.bytes.size() < chunk_size;
    return chunk;
}

// ---------------------------------------------------------------------------
// download_to_file
// ---------------------------------------------------------------------------

std::int64_t Client::download_to_file(const FileRef& file,
                                       const std::string& output_path,
                                       std::size_t chunk_size) {
    auto stream = stream_download(file, chunk_size);
    require_session();

    if (output_path.empty() ||
        output_path.find('\0') != std::string::npos) {
        throw std::invalid_argument("invalid download destination");
    }

    std::string pattern = output_path + ".stream-XXXXXX";
    int fd = ::mkostemp(pattern.data(), O_CLOEXEC);

    if (fd < 0) {
        throw errors::FileTransferError(
            "cannot create temporary download file");
    }

    try {
        std::int64_t written = 0;

        for (const auto& chunk : stream) {
            if (!detail::write_all(fd, chunk.data(), chunk.size())) {
                throw errors::FileTransferError(
                    "stream download write failed");
            }
            written += static_cast<std::int64_t>(chunk.size());
        }

        if (file.file_size > 0 && written != file.file_size) {
            throw errors::FileTransferError(
                "stream download size mismatch");
        }

        if (current_stop_token().stop_requested()) {
            throw errors::CancelledError("stream download cancelled");
        }

        struct stat opened{}, named{};
        if (::fstat(fd, &opened) != 0 ||
            ::lstat(pattern.c_str(), &named) != 0 ||
            !S_ISREG(named.st_mode) ||
            opened.st_nlink != 1 ||
            opened.st_dev != named.st_dev ||
            opened.st_ino != named.st_ino) {
            throw errors::FileTransferError(
                "temporary download file changed");
        }

        const int close_result = ::close(fd);
        fd = -1;

        if (close_result != 0) {
            throw errors::FileTransferError(
                "stream download close failed");
        }

        std::filesystem::rename(pattern, output_path);
        return written;

    } catch (...) {
        if (fd >= 0) ::close(fd);
        ::unlink(pattern.c_str());
        throw;
    }
}

// ---------------------------------------------------------------------------
// peer_cache / cache_peer
// ---------------------------------------------------------------------------

PeerCache* Client::peer_cache() {
    // Lazily open the peer cache in the same SQLite file as the session.
    // session_path() returns the path set at Client construction, or empty
    // for an in-memory session.
    if (!peer_cache_) {
        const std::string& path = options_.session_path;
        if (path.empty() || path == ":memory:") {
            // No persistent cache available for in-memory sessions.
            return nullptr;
        }
        peer_cache_ = std::make_unique<PeerCache>(path);
    }
    return peer_cache_.get();
}

void Client::cache_peer(const PeerRef& peer,
                         const std::string& username,
                         const std::string& display_name) {
    if (auto* cache = peer_cache()) {
        cache->store(peer, username, display_name);
    }
}

} // namespace cppgram
