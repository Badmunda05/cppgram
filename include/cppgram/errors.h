#pragma once

/**
 * @file errors.h
 * @brief Typed error hierarchy with structured context, and categorisation of every error this library throws.
 *
 * The new classes live in cppgram::errors. The existing error types (cppgram::mtproto::RpcError, FloodWaitError,
 * AuthError, ConnectionError, ...) are unchanged. Errors of the independent Bot API layer derive from errors::Error.
 * categorize() maps the MTProto types to a Category,
 * so callers can branch on the category without parsing messages.
 */

#include <chrono>
#include <cstdint>
#include <exception>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace cppgram::errors {

enum class Category : std::uint8_t {
    Unknown,
    Network,
    Timeout,
    Authentication,
    Authorization,
    Rpc,
    BotApi,
    FloodWait,
    Session,
    Serialization,
    Transport,
    FileTransfer,
    Cancelled,
    Crypto,
    Proxy,
    // RPC sub-categories (Phase A — advanced-client-api)
    AlreadyParticipant,
    UserPrivacyRestricted,
    PeerFlood,
    SlowModeWait,
    ChatWriteForbidden,
    AdminRequired,
    AuthKeyUnregistered,
    PasswordRequired,
    InvalidPhoneCode,
    PhoneNumberInvalid,
    UsernameInvalid,
    DcMigration,
    FileMigrate,
    PhoneMigrate,
};

/// Stable lower-case name, for example "flood_wait". Never changes for an existing value.
std::string_view to_string(Category category) noexcept;

/// Structured fields attached to an error. Every field is optional and may be empty.
struct Context {
    std::string method; ///< API method or RPC name, for example "sendMessage"
    std::optional<std::int64_t> code; ///< Telegram or Bot API error code
    std::string request_id; ///< Correlation id, when the caller supplies one
    std::optional<std::chrono::seconds> retry_after; ///< How long to wait before retrying
    std::optional<int> dc_id; ///< Data centre involved, when known
};

/**
 * @brief Base class of the new error types. Derives from std::runtime_error, so catch (std::runtime_error&) still works.
 */
class Error : public std::runtime_error {
public:
    Error(Category category, const std::string& message, Context context = {})
        : std::runtime_error(message)
        , category_(category)
        , context_(std::move(context)) {
    }

    virtual Category category() const noexcept {
        return category_;
    }
    const Context& context() const noexcept {
        return context_;
    }
    const std::string& method() const noexcept {
        return context_.method;
    }
    std::optional<std::int64_t> code() const noexcept {
        return context_.code;
    }
    const std::string& request_id() const noexcept {
        return context_.request_id;
    }
    std::optional<std::chrono::seconds> retry_after() const noexcept {
        return context_.retry_after;
    }

private:
    Category category_;
    Context context_;
};

class NetworkError : public Error {
public:
    explicit NetworkError(const std::string& message, Context context = {})
        : Error(Category::Network, message, std::move(context)) {
    }
};

class TimeoutError : public Error {
public:
    explicit TimeoutError(const std::string& message, Context context = {})
        : Error(Category::Timeout, message, std::move(context)) {
    }
};

/// Login or credentials were rejected, or a Web App signature did not verify.
class AuthenticationError : public Error {
public:
    explicit AuthenticationError(const std::string& message, Context context = {})
        : Error(Category::Authentication, message, std::move(context)) {
    }
};

/// The account or bot is not allowed to perform the operation.
class AuthorizationError : public Error {
public:
    explicit AuthorizationError(const std::string& message, Context context = {})
        : Error(Category::Authorization, message, std::move(context)) {
    }
};

class RpcError : public Error {
public:
    explicit RpcError(const std::string& message, Context context = {})
        : Error(Category::Rpc, message, std::move(context)) {
    }
};

class BotApiError : public Error {
public:
    explicit BotApiError(const std::string& message, Context context = {})
        : Error(Category::BotApi, message, std::move(context)) {
    }
};

class FloodWaitError : public RpcError {
public:
    /// Constructs from a Telegram FLOOD_WAIT_X error message. `seconds` is the parsed delay, or 0 if not parseable.
    explicit FloodWaitError(const std::string& message, Context context = {}, std::int32_t seconds = 0)
        : RpcError(message, std::move(context))
        , seconds_(seconds) {
    }

    /// Seconds to wait before retrying. Zero means the value was not parseable from the error message.
    Category category() const noexcept override {
        return Category::FloodWait;
    }

    std::int32_t seconds() const noexcept {
        return seconds_;
    }

private:
    std::int32_t seconds_ = 0;
};

class SessionError : public Error {
public:
    explicit SessionError(const std::string& message, Context context = {})
        : Error(Category::Session, message, std::move(context)) {
    }
};

class SerializationError : public Error {
public:
    explicit SerializationError(const std::string& message, Context context = {})
        : Error(Category::Serialization, message, std::move(context)) {
    }
};

class TransportError : public Error {
public:
    explicit TransportError(const std::string& message, Context context = {})
        : Error(Category::Transport, message, std::move(context)) {
    }
};

class FileTransferError : public Error {
public:
    explicit FileTransferError(const std::string& message, Context context = {})
        : Error(Category::FileTransfer, message, std::move(context)) {
    }
};

class CancelledError : public Error {
public:
    explicit CancelledError(const std::string& message, Context context = {})
        : Error(Category::Cancelled, message, std::move(context)) {
    }
};

// ---------------------------------------------------------------------------
// Phase A: Typed RPC error subclasses (advanced-client-api)
// Each represents a distinct Telegram RPC error family. All derive from
// RpcError so existing catch (const RpcError&) blocks continue to work.
// ---------------------------------------------------------------------------

/// Thrown when the account is already a participant of the chat/channel (ALREADY_PARTICIPANT).
class AlreadyParticipantError : public RpcError {
public:
    explicit AlreadyParticipantError(const std::string& message, Context context = {})
        : RpcError(message, std::move(context)) {
    }
    Category category() const noexcept override {
        return Category::AlreadyParticipant;
    }
};

/// Thrown when the target user's privacy settings prevent the operation (USER_PRIVACY_RESTRICTED).
class UserPrivacyRestrictedError : public RpcError {
public:
    explicit UserPrivacyRestrictedError(const std::string& message, Context context = {})
        : RpcError(message, std::move(context)) {
    }
    Category category() const noexcept override {
        return Category::UserPrivacyRestricted;
    }
};

/// Thrown when too many messages have been sent to a user (PEER_FLOOD). Different from FloodWaitError.
class PeerFloodError : public RpcError {
public:
    explicit PeerFloodError(const std::string& message, Context context = {})
        : RpcError(message, std::move(context)) {
    }
    Category category() const noexcept override {
        return Category::PeerFlood;
    }
};

/// Thrown when SLOW_MODE_WAIT_X is returned. `seconds` is the parsed delay.
class SlowModeWaitError : public RpcError {
public:
    explicit SlowModeWaitError(const std::string& message, Context context = {}, std::int32_t seconds = 0)
        : RpcError(message, std::move(context))
        , seconds_(seconds) {
    }

    /// Seconds remaining in slow-mode cooldown. Zero if not parseable.
    std::int32_t seconds() const noexcept {
        return seconds_;
    }
    Category category() const noexcept override {
        return Category::SlowModeWait;
    }

private:
    std::int32_t seconds_ = 0;
};

/// Thrown when writing to the chat is forbidden for the account (CHAT_WRITE_FORBIDDEN).
class ChatWriteForbiddenError : public RpcError {
public:
    explicit ChatWriteForbiddenError(const std::string& message, Context context = {})
        : RpcError(message, std::move(context)) {
    }
    Category category() const noexcept override {
        return Category::ChatWriteForbidden;
    }
};

/// Thrown when the operation requires admin rights (CHAT_ADMIN_REQUIRED, USER_NOT_PARTICIPANT combined).
class AdminRequiredError : public RpcError {
public:
    explicit AdminRequiredError(const std::string& message, Context context = {})
        : RpcError(message, std::move(context)) {
    }
    Category category() const noexcept override {
        return Category::AdminRequired;
    }
};

/// Thrown when the auth key is unknown to the server (AUTH_KEY_UNREGISTERED).
/// The session should be cleared and the user asked to log in again.
class AuthKeyUnregisteredError : public RpcError {
public:
    explicit AuthKeyUnregisteredError(const std::string& message, Context context = {})
        : RpcError(message, std::move(context)) {
    }
    Category category() const noexcept override {
        return Category::AuthKeyUnregistered;
    }
};

/// Thrown when a 2FA password is required but was not provided (SESSION_PASSWORD_NEEDED).
class PasswordRequiredError : public RpcError {
public:
    explicit PasswordRequiredError(const std::string& message, Context context = {})
        : RpcError(message, std::move(context)) {
    }
    Category category() const noexcept override {
        return Category::PasswordRequired;
    }
};

/// Thrown when the phone confirmation code is invalid (PHONE_CODE_INVALID, PHONE_CODE_EXPIRED).
class InvalidPhoneCodeError : public RpcError {
public:
    bool expired = false; ///< True when the code was correct format but has expired.
    explicit InvalidPhoneCodeError(const std::string& message, Context context = {}, bool expired = false)
        : RpcError(message, std::move(context))
        , expired(expired) {
    }
    Category category() const noexcept override {
        return Category::InvalidPhoneCode;
    }
};

/// Thrown when the phone number is not registered or has an invalid format (PHONE_NUMBER_INVALID).
class PhoneNumberInvalidError : public RpcError {
public:
    explicit PhoneNumberInvalidError(const std::string& message, Context context = {})
        : RpcError(message, std::move(context)) {
    }
    Category category() const noexcept override {
        return Category::PhoneNumberInvalid;
    }
};

/// Thrown when the username is not valid, occupied, or reserved (USERNAME_INVALID, USERNAME_NOT_MODIFIED, etc.).
class UsernameInvalidError : public RpcError {
public:
    explicit UsernameInvalidError(const std::string& message, Context context = {})
        : RpcError(message, std::move(context)) {
    }
    Category category() const noexcept override {
        return Category::UsernameInvalid;
    }
};

/// Thrown on a 303 DC migration error (PHONE_MIGRATE_X, FILE_MIGRATE_X, NETWORK_MIGRATE_X, USER_MIGRATE_X).
/// The library handles these internally for most calls; exposed here so callers can catch them if needed.
class DcMigrationError : public RpcError {
public:
    int dc_id = 0; ///< Target DC number.
    explicit DcMigrationError(const std::string& message, Context context = {}, int dc_id = 0)
        : RpcError(message, std::move(context))
        , dc_id(dc_id) {
    }
    Category category() const noexcept override {
        return Category::DcMigration;
    }
};

/// FILE_MIGRATE_X variant of DcMigrationError.
class FileMigrateError : public DcMigrationError {
public:
    explicit FileMigrateError(const std::string& message, Context context = {}, int dc_id = 0)
        : DcMigrationError(message, std::move(context), dc_id) {
    }
    Category category() const noexcept override {
        return Category::FileMigrate;
    }
};

/// PHONE_MIGRATE_X variant of DcMigrationError.
class PhoneMigrateError : public DcMigrationError {
public:
    explicit PhoneMigrateError(const std::string& message, Context context = {}, int dc_id = 0)
        : DcMigrationError(message, std::move(context), dc_id) {
    }
    Category category() const noexcept override {
        return Category::PhoneMigrate;
    }
};

// ---------------------------------------------------------------------------
// Factory: build a typed RPC error from a raw Telegram error code + message.
// The returned pointer is heap-allocated and owned by the caller (or directly
// thrown). Returns nullptr when the code / message does not match any typed
// subclass, in which case the caller should throw RpcError.
// ---------------------------------------------------------------------------

/**
 * @brief Build a typed RPC error from a Telegram error code and message string.
 *
 * Returns a fully constructed typed subclass of RpcError (or RpcError itself)
 * depending on `message`. Never returns nullptr. The returned unique_ptr should
 * be thrown or re-used.
 *
 * Example:
 * @code
 *   throw *RpcError::classify(400, "ALREADY_PARTICIPANT");
 * @endcode
 */
[[nodiscard]] std::unique_ptr<RpcError> classify_rpc_error(std::int32_t code, std::string_view message,
                                                           Context context = {});

/**
 * @brief Category of any exception. Errors of this library are classified by type. Other exceptions are Unknown.
 * Never throws.
 */
Category categorize(const std::exception& e) noexcept;

/**
 * @brief Structured context of any exception. Fields come from the error where the library records them, otherwise
 * they are empty. Can throw std::bad_alloc while copying strings.
 */
Context context_of(const std::exception& e);

} // namespace cppgram::errors
