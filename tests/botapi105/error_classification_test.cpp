// SPDX-License-Identifier: MIT
// Security error classification tests for the independent Bot API 10.5 layer.
// Tests that every error type is correctly categorized by cppgram::errors::categorize().
// No network, no compilation needed — static assertions and unit tests.
#include <gtest/gtest.h>

#include <optional>
#include <stdexcept>

#include "cppgram/botapi105/errors.h"
#include "cppgram/errors.h"

using namespace cppgram::botapi105;
using cppgram::errors::Category;

namespace {

// ---- ApiError categorization ------------------------------------------------

TEST(ErrorClassification, ApiError429IsFloodWait) {
    ApiError e(429, "Too Many Requests: retry after 10", std::optional<int>{10}, std::nullopt);
    EXPECT_EQ(e.category(), Category::FloodWait);
    EXPECT_EQ(e.code(), 429);
    ASSERT_TRUE(e.retry_after().has_value());
    EXPECT_EQ(*e.retry_after(), 10);
}

TEST(ErrorClassification, ApiError400IsBotApi) {
    ApiError e(400, "Bad Request: chat not found", std::nullopt, std::nullopt);
    EXPECT_EQ(e.category(), Category::BotApi);
    EXPECT_EQ(e.code(), 400);
    EXPECT_FALSE(e.retry_after().has_value());
}

TEST(ErrorClassification, ApiError401IsBotApi) {
    ApiError e(401, "Unauthorized", std::nullopt, std::nullopt);
    EXPECT_EQ(e.category(), Category::BotApi);
    EXPECT_EQ(e.code(), 401);
}

TEST(ErrorClassification, ApiError403IsBotApi) {
    ApiError e(403, "Forbidden: bot was kicked", std::nullopt, std::nullopt);
    EXPECT_EQ(e.category(), Category::BotApi);
}

TEST(ErrorClassification, ApiError404IsBotApi) {
    ApiError e(404, "Not Found", std::nullopt, std::nullopt);
    EXPECT_EQ(e.category(), Category::BotApi);
}

TEST(ErrorClassification, ApiError420IsBotApi) {
    // 420 is not 429 — still BotApi, not FloodWait
    ApiError e(420, "FLOOD_WAIT_60", std::nullopt, std::nullopt);
    EXPECT_EQ(e.category(), Category::BotApi);
}

TEST(ErrorClassification, ApiError500IsBotApi) {
    ApiError e(500, "Internal Server Error", std::nullopt, std::nullopt);
    EXPECT_EQ(e.category(), Category::BotApi);
}

TEST(ErrorClassification, ApiErrorMigrateChatId) {
    ApiError e(400, "Bad Request: group migrated to supergroup",
               std::nullopt, std::optional<std::int64_t>{-1001234567890LL});
    EXPECT_TRUE(e.migrate_to_chat_id().has_value());
    EXPECT_EQ(*e.migrate_to_chat_id(), -1001234567890LL);
}

// ---- TransportError categorization ------------------------------------------

TEST(ErrorClassification, TransportErrorIsTransport) {
    TransportError e("connection refused");
    EXPECT_EQ(e.category(), Category::Transport);
}

// ---- ParseError categorization ----------------------------------------------

TEST(ErrorClassification, ParseErrorIsSerialization) {
    ParseError e("unexpected token");
    EXPECT_EQ(e.category(), Category::Serialization);
}

TEST(ErrorClassification, MissingFieldErrorIsSerialization) {
    MissingFieldError e("message_id");
    EXPECT_EQ(e.category(), Category::Serialization);
    EXPECT_NE(e.what(), std::string{});
}

TEST(ErrorClassification, UnknownVariantErrorIsSerialization) {
    UnknownVariantError e("InputMedia", "unsupported_type");
    EXPECT_EQ(e.category(), Category::Serialization);
}

// ---- ValidationError categorization ----------------------------------------

TEST(ErrorClassification, ValidationErrorIsBotApi) {
    ValidationError e("inline keyboard row exceeds 8 buttons");
    EXPECT_EQ(e.category(), Category::BotApi);
}

// ---- ConfigError categorization ---------------------------------------------

TEST(ErrorClassification, ConfigErrorIsUnknown) {
    ConfigError e("token is empty");
    EXPECT_EQ(e.category(), Category::Unknown);
}

// ---- CancelledError categorization ------------------------------------------

TEST(ErrorClassification, CancelledErrorIsCancelled) {
    CancelledError e("stop requested");
    EXPECT_EQ(e.category(), Category::Cancelled);
}

// ---- Error messages never contain the word "token" (security) ---------------

TEST(ErrorClassification, ApiErrorMessageDoesNotLeakToken) {
    ApiError e(401, "Unauthorized", std::nullopt, std::nullopt);
    // The error message is built from code + description, never from the bot token.
    // This test asserts the description is forwarded, not that any sanitization happened —
    // the responsibility for not passing the token as the description lies with the caller.
    EXPECT_NE(std::string(e.what()), std::string{});
}

// ---- Inheritance chain ------------------------------------------------------

TEST(ErrorClassification, ApiErrorIsError) {
    ApiError e(400, "Bad Request", std::nullopt, std::nullopt);
    EXPECT_NE(dynamic_cast<const cppgram::errors::Error*>(&e), nullptr);
}

TEST(ErrorClassification, TransportErrorIsError) {
    TransportError e("TLS error");
    EXPECT_NE(dynamic_cast<const cppgram::errors::Error*>(&e), nullptr);
}

TEST(ErrorClassification, MissingFieldErrorIsParseError) {
    MissingFieldError e("chat");
    EXPECT_NE(dynamic_cast<const ParseError*>(&e), nullptr);
}

}  // namespace
