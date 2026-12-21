// SPDX-License-Identifier: MIT
// CppGram stable public header — media upload / download helpers.
//
// Provides upload descriptors (local file, URL, file_id re-use) for use with
// Bot API send* methods and the MTProto upload engine.
//
// Example:
//   #include <cppgram/media.hpp>
//   bot.send_photo(chat_id, cppgram::media::LocalFile{"/tmp/photo.jpg"});
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <variant>

namespace cppgram::media {

/// A local filesystem path to upload. The file is read when the request is sent.
struct LocalFile {
    std::filesystem::path path;
    std::string mime_type{};          // inferred from extension if empty
};

/// A publicly accessible URL; Telegram fetches the file server-side.
struct RemoteUrl {
    std::string url;
};

/// Reuse a file already uploaded to Telegram by its file_id.
struct FileId {
    std::string id;
};

/// Discriminated union covering all three upload modes.
using Source = std::variant<LocalFile, RemoteUrl, FileId>;

// ---------------------------------------------------------------------------
// MIME type helpers
// ---------------------------------------------------------------------------

/// Returns the MIME type inferred from the file extension, or "application/octet-stream".
[[nodiscard]] inline std::string mime_from_extension(const std::filesystem::path& p) {
    const auto ext = p.extension().string();
    if (ext == ".jpg"  || ext == ".jpeg") return "image/jpeg";
    if (ext == ".png")                    return "image/png";
    if (ext == ".gif")                    return "image/gif";
    if (ext == ".webp")                   return "image/webp";
    if (ext == ".mp4")                    return "video/mp4";
    if (ext == ".mp3")                    return "audio/mpeg";
    if (ext == ".ogg")                    return "audio/ogg";
    if (ext == ".webm")                   return "video/webm";
    if (ext == ".pdf")                    return "application/pdf";
    return "application/octet-stream";
}

} // namespace cppgram::media
