// SPDX-License-Identifier: MIT
// Phase D regression tests: ExponentialBackoffPolicy, NoRetryPolicy,
// RetryDecision fields, parse_wait logic.
// Pure offline — no network, no Client.
#include <gtest/gtest.h>

#include <chrono>

#include "cppgram/retry.hpp"

using namespace cppgram;
using namespace std::chrono_literals;

// ---------------------------------------------------------------------------
// NoRetryPolicy
// ---------------------------------------------------------------------------

TEST(PhaseD_Retry, NoRetryPolicy_NeverRetries) {
    NoRetryPolicy p;
    EXPECT_EQ(p.max_attempts(), 1);
    auto d = p.on_failure(0, 500, "INTERNAL");
    EXPECT_FALSE(d.should_retry);
}

// ---------------------------------------------------------------------------
// ExponentialBackoffPolicy — FLOOD_WAIT
// ---------------------------------------------------------------------------

TEST(PhaseD_Retry, FloodWait420_ReturnsRetry) {
    ExponentialBackoffPolicy p(5, 1s, 60s, /*honour_flood_wait=*/true);
    auto d = p.on_failure(0, 420, "FLOOD_WAIT_30");
    EXPECT_TRUE(d.should_retry);
    EXPECT_EQ(d.wait_before, 30s);
}

TEST(PhaseD_Retry, FloodWait_LargeDelay_PreservesServerWait) {
    ExponentialBackoffPolicy p(5, 1s, 10s, true);
    // Server-prescribed waits must never be shortened.
    auto d = p.on_failure(0, 420, "FLOOD_WAIT_300");
    EXPECT_TRUE(d.should_retry);
    EXPECT_EQ(d.wait_before, 300s);
}

TEST(PhaseD_Retry, FloodWait_HonourFalse_DoesNotRetry) {
    ExponentialBackoffPolicy p(5, 1s, 60s, /*honour_flood_wait=*/false);
    auto d = p.on_failure(0, 420, "FLOOD_WAIT_30");
    EXPECT_FALSE(d.should_retry);
    EXPECT_EQ(d.wait_before, 0ms);
}

TEST(PhaseD_Retry, FloodWait_MalformedSuffix_DoesNotRetry) {
    ExponentialBackoffPolicy p(5, 1s, 60s, true);
    auto d = p.on_failure(0, 420, "FLOOD_WAIT_");
    EXPECT_FALSE(d.should_retry);
    EXPECT_EQ(d.wait_before, 0ms);
}

// ---------------------------------------------------------------------------
// ExponentialBackoffPolicy — 500 internal server error
// ---------------------------------------------------------------------------

TEST(PhaseD_Retry, InternalServerError_Retries) {
    ExponentialBackoffPolicy p(5, 1s, 60s);
    auto d = p.on_failure(0, 500, "INTERNAL_SERVER_ERROR");
    EXPECT_TRUE(d.should_retry);
    EXPECT_EQ(d.wait_before, 1s);  // base * 2^0 = 1s
}

TEST(PhaseD_Retry, InternalServerError_SecondAttempt_DoublesDelay) {
    ExponentialBackoffPolicy p(5, 1s, 60s);
    auto d = p.on_failure(1, 500, "INTERNAL_SERVER_ERROR");
    EXPECT_TRUE(d.should_retry);
    EXPECT_EQ(d.wait_before, 2s);  // base * 2^1 = 2s
}

TEST(PhaseD_Retry, InternalServerError_CappedAtMaxDelay) {
    ExponentialBackoffPolicy p(20, 1s, 10s);
    // attempt 10 → base * 2^10 = 1024s, capped to 10s.
    auto d = p.on_failure(10, 500, "INTERNAL_SERVER_ERROR");
    EXPECT_TRUE(d.should_retry);
    EXPECT_EQ(d.wait_before, 10s);
}

// ---------------------------------------------------------------------------
// ExponentialBackoffPolicy — non-retryable errors
// ---------------------------------------------------------------------------

TEST(PhaseD_Retry, BadRequest400_NotRetried) {
    ExponentialBackoffPolicy p;
    auto d = p.on_failure(0, 400, "PEER_ID_INVALID");
    EXPECT_FALSE(d.should_retry);
}

TEST(PhaseD_Retry, Auth401_NotRetried) {
    ExponentialBackoffPolicy p;
    auto d = p.on_failure(0, 401, "AUTH_KEY_UNREGISTERED");
    EXPECT_FALSE(d.should_retry);
}

TEST(PhaseD_Retry, Forbidden403_NotRetried) {
    ExponentialBackoffPolicy p;
    auto d = p.on_failure(0, 403, "CHAT_WRITE_FORBIDDEN");
    EXPECT_FALSE(d.should_retry);
}

// ---------------------------------------------------------------------------
// ExponentialBackoffPolicy — max_attempts exhausted
// ---------------------------------------------------------------------------

TEST(PhaseD_Retry, MaxAttemptsExhausted_StopsRetrying) {
    ExponentialBackoffPolicy p(3, 1s, 60s);
    EXPECT_EQ(p.max_attempts(), 3);
    // attempt 2 == last attempt (0-based: 0, 1, 2 → max_attempts-1)
    auto d = p.on_failure(2, 500, "INTERNAL");
    EXPECT_FALSE(d.should_retry);
}

TEST(PhaseD_Retry, UnlimitedAttempts_AlwaysRetries) {
    ExponentialBackoffPolicy p(0, 1s, 60s);
    EXPECT_EQ(p.max_attempts(), 0);
    auto d = p.on_failure(999, 500, "INTERNAL");
    EXPECT_TRUE(d.should_retry);
}

// ---------------------------------------------------------------------------
// default_retry_policy factory
// ---------------------------------------------------------------------------

TEST(PhaseD_Retry, DefaultPolicy_IsExponential) {
    auto p = default_retry_policy();
    ASSERT_NE(p, nullptr);
    EXPECT_GT(p->max_attempts(), 1);
    // Default should retry on 500.
    auto d = p->on_failure(0, 500, "INTERNAL");
    EXPECT_TRUE(d.should_retry);
}
