// SPDX-License-Identifier: MIT
// CppGram stable public header — Retry policy interface.
//
// RetryPolicy controls how the Client retries failed RPC calls:
//   - Which errors are retryable (FLOOD_WAIT, network errors, etc.)
//   - How long to wait before each retry attempt
//   - The maximum number of attempts before giving up
//
// Independent design — Telethon uses a fixed retry loop in Sender;
// Grammers bakes retries into the transport layer. CppGram exposes a
// pluggable policy interface so callers can tune behaviour per-call.
// No source copied.
//
// Usage:
//   // Default: exponential backoff, up to 5 retries.
//   client.set_retry_policy(ExponentialBackoffPolicy{});
//
//   // Per-call override:
//   auto result = client.with_retry(NoRetryPolicy{}).call_rpc(req);
//
//   // Custom policy:
//   class MyPolicy : public RetryPolicy { ... };
#pragma once

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>

namespace cppgram {

// ---------------------------------------------------------------------------
// RetryDecision — what the policy wants to do after a failure.
// ---------------------------------------------------------------------------
struct RetryDecision {
    bool          should_retry = false;
    std::chrono::milliseconds wait_before{0}; ///< Sleep this long before next attempt.
};

// ---------------------------------------------------------------------------
// RetryPolicy — pure abstract interface.
// ---------------------------------------------------------------------------
class RetryPolicy {
public:
    virtual ~RetryPolicy() = default;

    /// Called after each failure. `attempt` is 0-based (0 = first failure).
    /// `error_code` is the MTProto RPC error code (e.g. 420, 500).
    /// `error_message` is the string from the server (e.g. "FLOOD_WAIT_30").
    /// Returns a RetryDecision (should_retry + delay).
    [[nodiscard]] virtual RetryDecision on_failure(
        int attempt,
        std::int32_t error_code,
        std::string_view error_message) const = 0;

    /// Maximum number of attempts (including the first). Zero means unlimited.
    [[nodiscard]] virtual int max_attempts() const noexcept = 0;
};

// ---------------------------------------------------------------------------
// NoRetryPolicy — never retries. Used for one-shot calls.
// ---------------------------------------------------------------------------
class NoRetryPolicy final : public RetryPolicy {
public:
    RetryDecision on_failure(int, std::int32_t, std::string_view) const override {
        return {false, {}};
    }
    int max_attempts() const noexcept override { return 1; }
};

// ---------------------------------------------------------------------------
// ExponentialBackoffPolicy — retries with exponential backoff.
//
// Retries on:
//   500 (internal server error)
//   420 FLOOD_WAIT_X — waits the prescribed X seconds then retries.
//   -503 transport timeouts (network layer)
//
// Does NOT retry on:
//   400 (bad request), 401 (auth), 403 (forbidden), 406 (not acceptable)
// ---------------------------------------------------------------------------
class ExponentialBackoffPolicy final : public RetryPolicy {
public:
    /// @param max_attempts   Total attempts including the first (default 5).
    /// @param base_delay     Initial wait on the first retry (default 1 s).
    /// @param max_delay      Ceiling for the computed backoff (default 60 s).
    /// @param flood_wait     If true, honour FLOOD_WAIT_X delays from the server.
    explicit ExponentialBackoffPolicy(
        int max_attempts_in                       = 5,
        std::chrono::milliseconds base_delay_in   = std::chrono::seconds(1),
        std::chrono::milliseconds max_delay_in    = std::chrono::seconds(60),
        bool honour_flood_wait_in                 = true)
        : max_attempts_(max_attempts_in)
        , base_delay_(base_delay_in)
        , max_delay_(max_delay_in)
        , honour_flood_wait_(honour_flood_wait_in) {}

    RetryDecision on_failure(int attempt,
                              std::int32_t error_code,
                              std::string_view error_message) const override;

    int max_attempts() const noexcept override { return max_attempts_; }

private:
    int                       max_attempts_;
    std::chrono::milliseconds base_delay_;
    std::chrono::milliseconds max_delay_;
    bool                      honour_flood_wait_;

    /// Parse the integer suffix from FLOOD_WAIT_X or SLOW_MODE_WAIT_X.
    static std::optional<std::chrono::milliseconds> parse_wait(std::string_view msg) noexcept;
};

// ---------------------------------------------------------------------------
// Factory helpers
// ---------------------------------------------------------------------------

/// Returns the default policy used by the Client when none is set.
[[nodiscard]] std::unique_ptr<RetryPolicy> default_retry_policy();

} // namespace cppgram
