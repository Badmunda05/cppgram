// SPDX-License-Identifier: MIT
#pragma once
#include "cppgram/mtproto/public_client.h"
#include <algorithm>
#include <cstdint>
#include <istream>
#include <ostream>

namespace cppgram::mtproto::public_api {

inline constexpr std::uint64_t upload_part_size = 512 * 1024;
inline constexpr std::uint64_t small_file_limit = 10 * 1024 * 1024;
inline constexpr std::uint64_t max_upload_parts = 4000; // conservative client-side bound

struct UploadPlan {
    std::uint64_t size;
    std::int32_t parts;
    bool big;
};
inline UploadPlan plan_upload(std::uint64_t size) {
    require(size > 0 && size <= upload_part_size * max_upload_parts, "invalid or unsupported file size");
    return {size, static_cast<std::int32_t>((size + upload_part_size - 1) / upload_part_size),
            size > small_file_limit};
}
inline std::string digest_hex(const Bytes& digest) {
    require(digest.size() == 16, "MD5 must contain 16 bytes");
    constexpr char hex[] = "0123456789abcdef";
    std::string result;
    for (auto b : digest) {
        result.push_back(hex[b >> 4]);
        result.push_back(hex[b & 15]);
    }
    return result;
}

// Caller supplies a known stream length and a fresh file ID. Read exactly that
// length. Small-file MD5 is a protocol checksum, not a security primitive.
// A failed call never produces an InputFile handle; no automatic resume.
template<class Session, class Digest = decltype(&md5)>
std::shared_ptr<tl::InputFile> upload_file(Session& session, std::istream& input,
    std::uint64_t size, std::string filename, std::int64_t file_id, Digest digest = &md5) {
    require(file_id != 0 && !filename.empty(), "file ID and filename required");
    const auto plan = plan_upload(size);
    Bytes small_bytes;
    if (!plan.big) small_bytes.reserve(static_cast<std::size_t>(size));
    std::uint64_t remaining = size;
    for (std::int32_t index = 0; index < plan.parts; ++index) {
        const auto n = static_cast<std::size_t>(std::min(remaining, upload_part_size));
        Bytes part(n);
        if (!input.read(reinterpret_cast<char*>(part.data()), static_cast<std::streamsize>(n)))
            throw std::runtime_error("upload input ended before declared size");
        bool accepted;
        if (plan.big) {
            fn::upload_saveBigFilePart r;
            r.file_id = file_id; r.file_part = index; r.file_total_parts = plan.parts;
            r.bytes = std::move(part);
            accepted = session.call(r);
        } else {
            small_bytes.insert(small_bytes.end(), part.begin(), part.end());
            fn::upload_saveFilePart r;
            r.file_id = file_id; r.file_part = index; r.bytes = std::move(part);
            accepted = session.call(r);
        }
        if (!accepted) throw std::runtime_error("server rejected an upload part");
        remaining -= n;
    }
    if (plan.big) {
        ty::inputFileBig r;
        r.id = file_id; r.parts = plan.parts; r.name = std::move(filename);
        return box<tl::InputFile>(std::move(r));
    }
    ty::inputFile r;
    r.id = file_id; r.parts = plan.parts; r.name = std::move(filename);
    r.md5_checksum = digest_hex(digest(small_bytes));
    return box<tl::InputFile>(std::move(r));
}

inline std::shared_ptr<tl::InputMedia> uploaded_photo(std::shared_ptr<tl::InputFile> file) {
    require(static_cast<bool>(file), "uploaded file required");
    ty::inputMediaUploadedPhoto photo; photo.file = std::move(file);
    return box<tl::InputMedia>(std::move(photo));
}
inline std::shared_ptr<tl::InputMedia> uploaded_document(std::shared_ptr<tl::InputFile> file,
    std::string filename, std::string mime_type) {
    require(file && !filename.empty() && !mime_type.empty(), "file, name and MIME type required");
    ty::documentAttributeFilename attr; attr.file_name = std::move(filename);
    ty::inputMediaUploadedDocument doc;
    doc.file = std::move(file); doc.mime_type = std::move(mime_type);
    doc.attributes.push_back(box<tl::DocumentAttribute>(std::move(attr)));
    return box<tl::InputMedia>(std::move(doc));
}
template<class Session>
tl::Updates send_media(Session& session, Peer peer, std::shared_ptr<tl::InputMedia> media,
    std::string caption, std::int64_t random_id, Markup markup = {}) {
    require(peer && media && random_id != 0, "peer, media and nonzero random ID required");
    fn::messages_sendMedia r;
    r.peer = std::move(peer); r.media = std::move(media); r.message = std::move(caption); r.random_id = random_id;
    if (markup) r.reply_markup = std::move(markup);
    return session.call(r);
}

inline std::shared_ptr<tl::InputFileLocation> document_location(std::int64_t id,
    std::int64_t hash, Bytes reference, std::string thumb = {}) {
    require(id != 0, "document ID required");
    ty::inputDocumentFileLocation loc;
    loc.id = id; loc.access_hash = hash; loc.file_reference = std::move(reference); loc.thumb_size = std::move(thumb);
    return box<tl::InputFileLocation>(std::move(loc));
}
inline std::shared_ptr<tl::InputFileLocation> photo_location(std::int64_t id,
    std::int64_t hash, Bytes reference, std::string thumb) {
    require(id != 0 && !thumb.empty(), "photo ID and size required");
    ty::inputPhotoFileLocation loc;
    loc.id = id; loc.access_hash = hash; loc.file_reference = std::move(reference); loc.thumb_size = std::move(thumb);
    return box<tl::InputFileLocation>(std::move(loc));
}
// Download exactly a caller-known file length, directly from a non-CDN DC.
// Use a temporary output stream/file and commit it only on success. A
// short response, extra bytes or CDN redirect is an error, never a success.
template<class Session>
void download_file(Session& session, std::shared_ptr<tl::InputFileLocation> location,
    std::uint64_t size, std::ostream& out) {
    require(location && size <= static_cast<std::uint64_t>(INT64_MAX), "invalid download parameters");
    std::uint64_t offset = 0;
    while (offset < size) {
        fn::upload_getFile r;
        r.location = location; r.offset = static_cast<std::int64_t>(offset);
        r.limit = static_cast<std::int32_t>(upload_part_size);
        auto result = session.call(r);
        const auto* file = std::get_if<ty::upload_file>(&result.value);
        if (!file) throw std::runtime_error("CDN redirect is unsupported by public media adapter");
        auto expected = std::min(size - offset, upload_part_size);
        if (file->bytes.size() != expected)
            throw std::runtime_error("download returned unexpected chunk length");
        out.write(reinterpret_cast<const char*>(file->bytes.data()), static_cast<std::streamsize>(expected));
        if (!out) throw std::runtime_error("download output write failed");
        offset += expected;
    }
}
} // namespace cppgram::mtproto::public_api
