#include "cppgram/errors.h"

#include <charconv>
#include <cstring>

#include "cppgram/mtproto/auth.h"
#include "cppgram/mtproto/cancel.h"
#include "cppgram/mtproto/connection.h"
#include "cppgram/mtproto/crypto.h"
#include "cppgram/mtproto/session.h"
#include "cppgram/mtproto/tl.h"
#include "cppgram/mtproto/transport.h"

namespace cppgram::errors {

std::string_view to_string(Category category) noexcept {
    switch (category) {
    case Category::Unknown:
        return "unknown";
    case Category::Network:
        return "network";
    case Category::Timeout:
        return "timeout";
    case Category::Authentication:
        return "authentication";
    case Category::Authorization:
        return "authorization";
    case Category::Rpc:
        return "rpc";
    case Category::BotApi:
        return "bot_api";
    case Category::FloodWait:
        return "flood_wait";
    case Category::Session:
        return "session";
    case Category::Serialization:
        return "serialization";
    case Category::Transport:
        return "transport";
    case Category::FileTransfer:
        return "file_transfer";
    case Category::Cancelled:
        return "cancelled";
    case Category::Crypto:
        return "crypto";
    case Category::Proxy:
        return "proxy";
    // Phase A additions
    case Category::AlreadyParticipant:
        return "already_participant";
    case Category::UserPrivacyRestricted:
        return "user_privacy_restricted";
    case Category::PeerFlood:
        return "peer_flood";
    case Category::SlowModeWait:
        return "slow_mode_wait";
    case Category::ChatWriteForbidden:
        return "chat_write_forbidden";
    case Category::AdminRequired:
        return "admin_required";
    case Category::AuthKeyUnregistered:
        return "auth_key_unregistered";
    case Category::PasswordRequired:
        return "password_required";
    case Category::InvalidPhoneCode:
        return "invalid_phone_code";
    case Category::PhoneNumberInvalid:
        return "phone_number_invalid";
    case Category::UsernameInvalid:
        return "username_invalid";
    case Category::DcMigration:
        return "dc_migration";
    case Category::FileMigrate:
        return "file_migrate";
    case Category::PhoneMigrate:
        return "phone_migrate";
    }
    return "unknown";
}

namespace {

// ---------------------------------------------------------------------------
// classify_rpc_error helpers
// ---------------------------------------------------------------------------

/// Parse a trailing _X integer suffix from a Telegram error string.
/// Returns nullopt for an invalid numeric suffix.
static std::optional<std::int32_t> parse_suffix_int(std::string_view msg, std::string_view prefix) noexcept {
    if (!msg.starts_with(prefix) || msg.size() <= prefix.size()) {
        return std::nullopt;
    }
    std::string_view digits = msg.substr(prefix.size());
    if (digits.find_first_not_of("0123456789") != std::string_view::npos) {
        return std::nullopt;
    }
    std::int32_t value = 0;
    auto [ptr, ec] = std::from_chars(digits.data(), digits.data() + digits.size(), value);
    if (ec != std::errc {} || ptr != digits.data() + digits.size() || value < 0) {
        return std::nullopt;
    }
    return value;
}

static bool starts_with(std::string_view s, std::string_view prefix) noexcept {
    return s.size() >= prefix.size() && s.substr(0, prefix.size()) == prefix;
}

// Order matters: more derived legacy types are tested before their bases.
Category legacy_category(const std::exception& e) noexcept {
    if (dynamic_cast<const mtproto::OperationCancelled*>(&e))
        return Category::Cancelled;
    if (dynamic_cast<const mtproto::FloodWaitError*>(&e))
        return Category::FloodWait;
    if (dynamic_cast<const mtproto::RpcError*>(&e))
        return Category::Rpc;
    if (dynamic_cast<const mtproto::ConnectionTimeout*>(&e))
        return Category::Timeout;
    if (dynamic_cast<const mtproto::ProxyError*>(&e))
        return Category::Proxy;
    if (dynamic_cast<const mtproto::ConnectionError*>(&e))
        return Category::Network;
    if (dynamic_cast<const mtproto::AuthError*>(&e))
        return Category::Authentication;
    if (dynamic_cast<const mtproto::TransportError*>(&e))
        return Category::Transport;
    if (dynamic_cast<const mtproto::TlError*>(&e))
        return Category::Serialization;
    if (dynamic_cast<const mtproto::SessionCorruptError*>(&e))
        return Category::Session;
    if (dynamic_cast<const mtproto::CryptoError*>(&e))
        return Category::Crypto;
    return Category::Unknown;
}

} // namespace

std::unique_ptr<RpcError> classify_rpc_error(std::int32_t code, std::string_view message, Context context) {
    // Telegram RPC errors consist of an HTTP-ish numeric code (400, 401, 403, 420, 500…)
    // and a machine-readable string like "FLOOD_WAIT_30".
    // We match on the string; the numeric code is a secondary hint.
    // Order: more specific patterns before less specific ones.

    // 420: rate-limiting family
    if (starts_with(message, "FLOOD_WAIT_")) {
        const auto parsed = parse_suffix_int(message, "FLOOD_WAIT_");
        if (!parsed) {
            context.code = code;
            return std::make_unique<RpcError>(std::string(message), std::move(context));
        }
        const std::int32_t secs = *parsed;
        context.code = code;
        context.retry_after = std::chrono::seconds(secs);
        return std::make_unique<FloodWaitError>(std::string(message), std::move(context), secs);
    }
    if (starts_with(message, "SLOW_MODE_WAIT_") || starts_with(message, "SLOWMODE_WAIT_")) {
        const auto parsed
            = parse_suffix_int(message, message.starts_with("SLOWMODE_WAIT_") ? "SLOWMODE_WAIT_" : "SLOW_MODE_WAIT_");
        if (!parsed) {
            context.code = code;
            return std::make_unique<RpcError>(std::string(message), std::move(context));
        }
        const std::int32_t secs = *parsed;
        context.code = code;
        context.retry_after = std::chrono::seconds(secs);
        return std::make_unique<SlowModeWaitError>(std::string(message), std::move(context), secs);
    }
    if (message == "PEER_FLOOD") {
        context.code = code;
        return std::make_unique<PeerFloodError>(std::string(message), std::move(context));
    }

    // 303: DC migration family
    if (code == 303) {
        const auto parsed = parse_suffix_int(message,
                                             message.starts_with("FILE_MIGRATE_")          ? "FILE_MIGRATE_"
                                                 : message.starts_with("PHONE_MIGRATE_")   ? "PHONE_MIGRATE_"
                                                 : message.starts_with("NETWORK_MIGRATE_") ? "NETWORK_MIGRATE_"
                                                                                           : "USER_MIGRATE_");
        if (!parsed || *parsed <= 0) {
            context.code = code;
            return std::make_unique<RpcError>(std::string(message), std::move(context));
        }
        const int dc = *parsed;
        context.code = code;
        context.dc_id = dc;
        if (starts_with(message, "FILE_MIGRATE_")) {
            return std::make_unique<FileMigrateError>(std::string(message), std::move(context), dc);
        }
        if (starts_with(message, "PHONE_MIGRATE_")) {
            return std::make_unique<PhoneMigrateError>(std::string(message), std::move(context), dc);
        }
        return std::make_unique<DcMigrationError>(std::string(message), std::move(context), dc);
    }

    // 401: authentication errors
    if (message == "AUTH_KEY_UNREGISTERED" || message == "AUTH_KEY_INVALID") {
        context.code = code;
        return std::make_unique<AuthKeyUnregisteredError>(std::string(message), std::move(context));
    }
    if (message == "SESSION_PASSWORD_NEEDED") {
        context.code = code;
        return std::make_unique<PasswordRequiredError>(std::string(message), std::move(context));
    }
    if (message == "PHONE_CODE_INVALID") {
        context.code = code;
        return std::make_unique<InvalidPhoneCodeError>(std::string(message), std::move(context), false);
    }
    if (message == "PHONE_CODE_EXPIRED") {
        context.code = code;
        return std::make_unique<InvalidPhoneCodeError>(std::string(message), std::move(context), true);
    }
    if (message == "PHONE_NUMBER_INVALID" || message == "PHONE_NUMBER_BANNED") {
        context.code = code;
        return std::make_unique<PhoneNumberInvalidError>(std::string(message), std::move(context));
    }

    // 400: bad-request errors
    if (message == "ALREADY_PARTICIPANT" || message == "USER_ALREADY_PARTICIPANT") {
        context.code = code;
        return std::make_unique<AlreadyParticipantError>(std::string(message), std::move(context));
    }
    if (message == "USER_PRIVACY_RESTRICTED") {
        context.code = code;
        return std::make_unique<UserPrivacyRestrictedError>(std::string(message), std::move(context));
    }
    if (message == "CHAT_WRITE_FORBIDDEN" || message == "MEGAGROUP_FORBIDDEN") {
        context.code = code;
        return std::make_unique<ChatWriteForbiddenError>(std::string(message), std::move(context));
    }
    if (message == "CHAT_ADMIN_REQUIRED" || message == "CHANNEL_PRIVATE") {
        context.code = code;
        return std::make_unique<AdminRequiredError>(std::string(message), std::move(context));
    }
    if (message == "USERNAME_INVALID" || message == "USERNAME_NOT_MODIFIED" || message == "USERNAME_OCCUPIED") {
        context.code = code;
        return std::make_unique<UsernameInvalidError>(std::string(message), std::move(context));
    }

    // Fall through: unrecognised RPC error
    context.code = code;
    return std::make_unique<RpcError>(std::string(message), std::move(context));
}

Category categorize(const std::exception& e) noexcept {
    if (const auto* own = dynamic_cast<const Error*>(&e))
        return own->category();
    return legacy_category(e);
}

Context context_of(const std::exception& e) {
    if (const auto* own = dynamic_cast<const Error*>(&e))
        return own->context();

    Context context;
    if (const auto* flood = dynamic_cast<const mtproto::FloodWaitError*>(&e)) {
        context.code = flood->code();
        context.retry_after = std::chrono::seconds(flood->seconds());
    } else if (const auto* rpc = dynamic_cast<const mtproto::RpcError*>(&e)) {
        context.code = rpc->code();
    }
    return context;
}

} // namespace cppgram::errors
