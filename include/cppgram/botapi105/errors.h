// SPDX-License-Identifier: MIT
// Errors of the independent Bot API 10.5 layer. Messages never contain the bot token or a request URL.
//
// The layer derives from cppgram::errors::Error. That class is header-only, so this layer gains categorize() support
// without linking cppgram_core. The shared classifier no longer needs any inherited Bot API type.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <utility>

#include "cppgram/errors.h"

namespace cppgram::botapi105 {

class Error : public errors::Error {
public:
    explicit Error(const std::string& message) : errors::Error(errors::Category::Unknown, message) {}
    Error(errors::Category category, const std::string& message, errors::Context context = {})
        : errors::Error(category, message, std::move(context)) {}
};

class ConfigError : public Error {
public:
    explicit ConfigError(const std::string& message) : Error(errors::Category::Unknown, message) {}
};

// Network, TLS or HTTP level failure, including a response that is not JSON.
class TransportError : public Error {
public:
    explicit TransportError(const std::string& message) : Error(errors::Category::Transport, message) {}
};

// The operation was stopped through Client::request_stop().
class CancelledError : public Error {
public:
    explicit CancelledError(const std::string& message) : Error(errors::Category::Cancelled, message) {}
};

class ParseError : public Error {
public:
    explicit ParseError(const std::string& message) : Error(errors::Category::Serialization, message) {}
};

class MissingFieldError : public ParseError {
public:
    explicit MissingFieldError(const std::string& key) : ParseError("missing required field: " + key) {}
};

// A tagged union received an unknown discriminator. The dispatcher reports it and keeps running.
class UnknownVariantError : public ParseError {
public:
    UnknownVariantError(const std::string& type, const std::string& tag)
        : ParseError("unknown " + type + " variant: " + tag) {}
};

// An outgoing object breaks a rule of the Bot API that can be checked before sending (for example an inline keyboard).
// The request is never sent.
class ValidationError : public Error {
public:
    explicit ValidationError(const std::string& message) : Error(errors::Category::BotApi, message) {}
};

// Telegram answered with ok=false. Rate limiting (429) is categorised as FloodWait, everything else as BotApi.
class ApiError : public Error {
public:
    ApiError(int code, std::string description, std::optional<int> retry_after,
             std::optional<std::int64_t> migrate_to_chat_id)
        : Error(code == 429 ? errors::Category::FloodWait : errors::Category::BotApi,
                "Telegram API error " + std::to_string(code) + ": " + description,
                make_context(code, retry_after)),
          code_(code),
          description_(std::move(description)),
          retry_after_(retry_after),
          migrate_to_chat_id_(migrate_to_chat_id) {}

    int code() const noexcept { return code_; }
    const std::string& description() const noexcept { return description_; }
    std::optional<int> retry_after() const noexcept { return retry_after_; }
    std::optional<std::int64_t> migrate_to_chat_id() const noexcept { return migrate_to_chat_id_; }

private:
    static errors::Context make_context(int code, std::optional<int> retry_after) {
        errors::Context context;
        context.code = code;
        if (retry_after) {
            context.retry_after = std::chrono::seconds(*retry_after);
        }
        return context;
    }

    int code_;
    std::string description_;
    std::optional<int> retry_after_;
    std::optional<std::int64_t> migrate_to_chat_id_;
};

}  // namespace cppgram::botapi105
