// SPDX-License-Identifier: MIT
#include "cppgram/botapi105/webhook.h"

#include <exception>
#include <utility>

#include "cppgram/botapi105/codec.h"
#include "cppgram/botapi105/errors.h"
#include "cppgram/botapi105/generated/schema_codec.h"

namespace cppgram::botapi105 {
namespace {

bool constant_time_equal(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) {
        return false;
    }
    unsigned char diff = 0;
    for (std::size_t i = 0; i < a.size(); ++i) {
        diff = static_cast<unsigned char>(diff | (static_cast<unsigned char>(a[i]) ^ static_cast<unsigned char>(b[i])));
    }
    return diff == 0;
}

}  // namespace

bool WebhookHandler::valid_secret(const std::string& secret) noexcept {
    if (secret.empty() || secret.size() > 256) {
        return false;
    }
    for (const char c : secret) {
        const bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
        if (!ok) {
            return false;
        }
    }
    return true;
}

WebhookHandler::WebhookHandler(Client& client, Dispatcher& dispatcher, std::string secret_token,
                               std::size_t max_body_bytes)
    : client_(client), dispatcher_(dispatcher), secret_(std::move(secret_token)), max_body_bytes_(max_body_bytes) {
    if (!valid_secret(secret_)) {
        throw ConfigError("the webhook secret token must be 1 to 256 characters from A-Z, a-z, 0-9, _ and -");
    }
}

WebhookResponse WebhookHandler::handle(const std::string& body, const std::string& secret_header) const {
    if (body.size() > max_body_bytes_) {
        return {413, "{}"};
    }
    if (!constant_time_equal(secret_, secret_header)) {
        return {401, "{}"};
    }
    json parsed;
    try {
        parsed = json::parse(body);
    } catch (const json::exception&) {
        return {400, "{}"};
    }
    if (!parsed.is_object()) {
        return {400, "{}"};
    }
    try {
        const Update update = decode<Update>(parsed);
        dispatcher_.dispatch(client_, update);
    } catch (const std::exception& error) {
        // Telegram retries on non-2xx answers. A bad update is reported and acknowledged.
        dispatcher_.report(error);
    }
    return {200, "{}"};
}

}  // namespace cppgram::botapi105
