// SPDX-License-Identifier: MIT
// Hand-written codecs. Included by generated/schema_codec.h inside namespace cppgram::botapi105.
// NOT COMPILED in this phase (docs/independence/VALIDATION_PENDING.md, V-BOTAPI-3).

// InputFile is input-only. A file upload is written as attach://<name> and its bytes go to the multipart body.
template <>
struct Codec<InputFile> {
    static void write(json& j, const InputFile& v, WriteContext& ctx) {
        if (!v.upload) {
            j = v.file_id;
            return;
        }
        FileUpload up = *v.upload;
        if (up.name.empty()) {
            up.name = "file" + std::to_string(ctx.next_attach++);
        }
        if (up.filename.empty()) {
            up.filename = up.name;
        }
        j = "attach://" + up.name;
        ctx.uploads.push_back(std::move(up));
    }
    static InputFile read(const json&) {
        throw ParseError("InputFile is an input-only type");
    }
};

// The specification says an inaccessible message always has date 0, and a regular message never does.
template <>
struct Codec<MaybeInaccessibleMessage> {
    static void write(json& j, const MaybeInaccessibleMessage& v, WriteContext& ctx) {
        std::visit([&](const auto& arm) { write_value(j, arm, ctx); }, v);
    }
    static MaybeInaccessibleMessage read(const json& j) {
        if (!j.is_object()) {
            throw ParseError("message object expected");
        }
        const auto it = j.find("date");
        if (it != j.end() && it->is_number_integer() && it->get<std::int64_t>() == 0) {
            return MaybeInaccessibleMessage{decode<std::shared_ptr<InaccessibleMessage>>(j)};
        }
        return MaybeInaccessibleMessage{decode<std::shared_ptr<Message>>(j)};
    }
};
