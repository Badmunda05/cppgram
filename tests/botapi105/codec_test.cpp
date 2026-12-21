// SPDX-License-Identifier: MIT
// Codec tests for the Bot API 10.5 layer. Expected values are the ones written in each test's JSON, not recalled data.
#include <gtest/gtest.h>

#include "cppgram/botapi105/botapi105.h"

using namespace cppgram::botapi105;

namespace {

json chat_json() {
    return json{{"id", 42}, {"type", "private"}};
}

}  // namespace

TEST(Codec, DecodesMessageAndIgnoresUnknownFields) {
    const json in{{"message_id", 7}, {"date", 1700000000}, {"chat", chat_json()}, {"text", "hi"},
                  {"future_field", {1, 2, 3}}};
    const auto message = decode<std::shared_ptr<Message>>(in);
    EXPECT_EQ(message->message_id, 7);
    EXPECT_EQ(message->chat->id, 42);
    ASSERT_TRUE(message->text.has_value());
    EXPECT_EQ(*message->text, "hi");
}

TEST(Codec, MissingRequiredFieldThrows) {
    const json in{{"id", 42}};  // Chat requires type
    EXPECT_THROW(decode<std::shared_ptr<Chat>>(in), MissingFieldError);
}

TEST(Codec, Int64IdentifiersKeepFullPrecision) {
    const json in{{"id", 9007199254740993LL}, {"is_bot", false}, {"first_name", "a"}};
    const auto user = decode<std::shared_ptr<User>>(in);
    EXPECT_EQ(user->id, 9007199254740993LL);
}

TEST(Codec, TaggedUnionDecodesByDiscriminator) {
    const json in{{"status", "creator"}, {"user", {{"id", 1}, {"is_bot", false}, {"first_name", "a"}}},
                  {"is_anonymous", false}};
    const auto member = decode<ChatMember>(in);
    ASSERT_EQ(member.index(), 0u);
    EXPECT_EQ(std::get<std::shared_ptr<ChatMemberOwner>>(member)->user->id, 1);
}

TEST(Codec, UnknownDiscriminatorThrowsUnknownVariant) {
    const json in{{"status", "not_a_status"}};
    EXPECT_THROW(decode<ChatMember>(in), UnknownVariantError);
}

TEST(Codec, DiscriminatorIsWrittenByDefault) {
    ChatMemberOwner owner;
    owner.user = std::make_shared<User>();
    WriteContext ctx;
    const json out = encode<ChatMember>(ChatMember{std::make_shared<ChatMemberOwner>(owner)}, ctx);
    EXPECT_EQ(out.at("status"), "creator");
}

TEST(Codec, InaccessibleMessageIsSelectedByDateZero) {
    const json in{{"chat", chat_json()}, {"message_id", 3}, {"date", 0}};
    const auto value = decode<MaybeInaccessibleMessage>(in);
    EXPECT_EQ(value.index(), 1u);
}

TEST(Codec, RegularMessageIsSelectedByNonZeroDate) {
    const json in{{"chat", chat_json()}, {"message_id", 3}, {"date", 5}};
    const auto value = decode<MaybeInaccessibleMessage>(in);
    EXPECT_EQ(value.index(), 0u);
}

TEST(Codec, RichTextParsesStringListAndObject) {
    EXPECT_EQ(std::get<std::string>(decode<RichText>(json("plain")).value), "plain");
    const auto list = decode<RichText>(json::array({"a", "b"}));
    EXPECT_EQ(std::get<RichTextList>(list.value).items.size(), 2u);
    const auto bold = decode<RichText>(json{{"type", "bold"}, {"text", "x"}});
    EXPECT_EQ(bold.value.index(), 2u);
}

TEST(Codec, OptionalFieldsAreOmittedWhenAbsent) {
    SendMessageParams params;
    params.chat_id = std::int64_t{123};
    params.text = "hi";
    WriteContext ctx;
    const json out = encode<SendMessageParams>(params, ctx);
    EXPECT_EQ(out.at("chat_id"), 123);
    EXPECT_EQ(out.at("text"), "hi");
    EXPECT_FALSE(out.contains("parse_mode"));
}

TEST(Codec, InputFileUploadWritesAttachReference) {
    SendDocumentParams params;
    params.chat_id = std::int64_t{1};
    params.document = InputFile::from_upload(FileUpload{"doc", "a.txt", "text/plain", "hello"});
    WriteContext ctx;
    const json out = encode<SendDocumentParams>(params, ctx);
    EXPECT_EQ(out.at("document"), "attach://doc");
    ASSERT_EQ(ctx.uploads.size(), 1u);
    EXPECT_EQ(ctx.uploads[0].data, "hello");
}
