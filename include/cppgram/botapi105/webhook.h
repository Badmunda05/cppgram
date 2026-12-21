// SPDX-License-Identifier: MIT
// Webhook request handling of the independent Bot API 10.5 layer. The application owns the HTTP server.
#pragma once

#include <cstddef>
#include <string>

#include "cppgram/botapi105/client.h"
#include "cppgram/botapi105/dispatch.h"

namespace cppgram::botapi105 {

struct WebhookResponse {
    int status = 200;
    std::string body{};
};

class WebhookHandler {
public:
    // secret_token must be 1 to 256 characters from A-Z, a-z, 0-9, '_' and '-' (the setWebhook rule).
    // Throws ConfigError when it is not. Client and dispatcher must outlive the handler.
    WebhookHandler(Client& client, Dispatcher& dispatcher, std::string secret_token,
                   std::size_t max_body_bytes = std::size_t{1} << 20);

    // Pass the raw request body and the value of the X-Telegram-Bot-Api-Secret-Token header (empty when absent).
    // Returns 401 for a wrong secret, 413 for an oversized body, 400 for invalid JSON, and 200 otherwise.
    // An update that cannot be decoded is reported to the dispatcher and still answered with 200.
    WebhookResponse handle(const std::string& body, const std::string& secret_header) const;

    static bool valid_secret(const std::string& secret) noexcept;

private:
    Client& client_;
    Dispatcher& dispatcher_;
    std::string secret_;
    std::size_t max_body_bytes_;
};

}  // namespace cppgram::botapi105
