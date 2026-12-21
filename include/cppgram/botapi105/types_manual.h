// SPDX-License-Identifier: MIT
// Hand-written value types of the Bot API 10.5 layer. Included by the generated schema.
#pragma once

#include <optional>
#include <string>
#include <utility>

namespace cppgram::botapi105 {

// A file to upload with multipart/form-data. The name is the multipart field name and is referenced as attach://name.
struct FileUpload {
    std::string name{};
    std::string filename{};
    std::string content_type{"application/octet-stream"};
    std::string data{};
};

// InputFile: an existing file_id or an HTTP URL (file_id), or a file to upload (upload).
struct InputFile {
    std::string file_id{};
    std::optional<FileUpload> upload{};

    static InputFile from_id(std::string id) {
        InputFile f;
        f.file_id = std::move(id);
        return f;
    }

    static InputFile from_upload(FileUpload file) {
        InputFile f;
        f.upload = std::move(file);
        return f;
    }
};

}  // namespace cppgram::botapi105
