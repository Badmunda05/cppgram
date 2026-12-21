// SPDX-License-Identifier: MIT
// CppGram — Retry policy implementation.
//
// Independent implementation — not ported from Telethon or Grammers.
// See include/cppgram/retry.hpp for design notes.

#include "cppgram/retry.hpp"
#include "cppgram/client.h"

#include <algorithm>
#include <charconv>
#include <string_view>

namespace cppgram {

// ---------------------------------------------------------------------------
// ExponentialBackoffPolicy::parse_wait
// ---------------------------------------------------------------------------

std::optional<std::chrono::milliseconds>
ExponentialBackoffPolicy::parse_wait(std::string_view msg) noexcept {
    for (const std::string_view prefix : {
            std::string_view("FLOOD_WAIT_"),
            std::string_view("SLOWMODE_WAIT_"),
            std::string_view("SLOW_MODE_WAIT_")}) {

        if (!msg.starts_with(prefix)) continue;

        const auto suffix = msg.substr(prefix.size());

        if (suffix.empty() ||
            suffix.find_first_not_of("0123456789") != std::string_view::npos) {
            return std::nullopt;
        }

        int seconds = 0;
        const auto [ptr, ec] = std::from_chars(
            suffix.data(), suffix.data() + suffix.size(), seconds);

        if (ec != std::errc{} ||
            ptr != suffix.data() + suffix.size()) {
            return std::nullopt;
        }

        return std::chrono::milliseconds(std::chrono::seconds(seconds));
    }

    return std::nullopt;
}

// ---------------------------------------------------------------------------
// ExponentialBackoffPolicy::on_failure
// ---------------------------------------------------------------------------

RetryDecision ExponentialBackoffPolicy::on_failure(int attempt,
                                                    std::int32_t error_code,
                                                    std::string_view error_message) const {
    // Never retry if we've exhausted attempts (caller checks max_attempts()).
    if (attempt < 0 || (max_attempts_ > 0 && attempt >= max_attempts_ - 1)) {
        return {false, {}};
    }

    // Never retry earlier than the server-prescribed wait.
    if (error_code == 420) {
        if (!honour_flood_wait_) return {false, {}};

        const auto wait = parse_wait(error_message);
        if (!wait) return {false, {}};

        return {true, *wait};
    }

    // 500 internal server error — retryable with backoff.
    // -503 transport timeout — retryable.
    if (error_code == 500 || error_code == -503) {
        // Exponential: base * 2^attempt, capped at max_delay_.
        const auto ceiling = std::max(
            max_delay_, std::chrono::milliseconds::zero());
        auto wait = std::clamp(
            base_delay_, std::chrono::milliseconds::zero(), ceiling);

        const int exponent = std::clamp(attempt, 0, 10);

        for (int i = 0; i < exponent; ++i) {
            if (wait > ceiling / 2) {
                wait = ceiling;
                break;
            }
            wait *= 2;
        }

        return {true, wait};
    }

    // 303 DC migration — not a retry; caller must migrate DC first.
    // 400 bad request, 401 auth, 403 forbidden — not retryable.
    return {false, {}};
}

// ---------------------------------------------------------------------------
// default_retry_policy
// ---------------------------------------------------------------------------

std::unique_ptr<RetryPolicy> default_retry_policy() {
    return std::make_unique<ExponentialBackoffPolicy>();
}

// ---------------------------------------------------------------------------
// Client::set_retry_policy / retry_policy
// ---------------------------------------------------------------------------

void Client::set_retry_policy(std::unique_ptr<RetryPolicy> policy) {
    custom_retry_enabled_ = static_cast<bool>(policy);
    retry_policy_ = policy ? std::move(policy) : default_retry_policy();
    if (session_) {
        session_->set_custom_retry_policy(
            custom_retry_enabled_ ? retry_policy_ : nullptr);
    }
}

const RetryPolicy& Client::retry_policy() const noexcept {
    return *retry_policy_;
}

} // namespace cppgram
