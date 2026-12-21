# Networking and Retry Policy

**Branch:** `advanced-client-api`

---

## Overview

CppGram's retry layer sits between the high-level `Client` methods and the raw MTProto
transport. All RPC calls routed through the high-level API honor the active `RetryPolicy`.
Raw `call_rpc()` calls bypass the retry layer by default.

---

## `RetryPolicy` Interface

```cpp
#include <cppgram/retry.hpp>

struct RetryDecision {
    bool                        should_retry;
    std::chrono::milliseconds   wait_before;
};

class RetryPolicy {
public:
    virtual RetryDecision on_failure(
        int              attempt,
        int32_t          error_code,
        std::string_view error_message
    ) const = 0;

    virtual int max_attempts() const noexcept = 0;
    virtual ~RetryPolicy() = default;
};
```

---

## Built-in Policies

### `NoRetryPolicy`

Never retries — every error propagates immediately as an exception.

```cpp
client.set_retry_policy(std::make_unique<cppgram::NoRetryPolicy>());
```

### `ExponentialBackoffPolicy` (default)

```cpp
cppgram::ExponentialBackoffPolicy policy{
    /*max_attempts=*/   5,
    /*base_delay=*/     std::chrono::seconds(1),
    /*max_delay=*/      std::chrono::minutes(1),
    /*honour_flood_wait=*/ true
};
client.set_retry_policy(
    std::make_unique<cppgram::ExponentialBackoffPolicy>(policy)
);
```

#### Retry Rules

| Error code / message | Behaviour |
|---------------------|-----------|
| `420 FLOOD_WAIT_N` | Wait exactly N seconds (capped at `max_delay + 5s`) |
| `500` / `-503` | Wait `base_delay × 2^attempt`, capped at `max_delay` |
| `400`, `401`, `403` | Never retry (client error or auth failure) |
| Any other code | Retry up to `max_attempts` with exponential backoff |
| `max_attempts` exhausted | `should_retry = false`, exception propagates |

#### `honour_flood_wait = false`

When disabled, `420 FLOOD_WAIT_N` is treated as a regular error with exponential backoff
instead of sleeping for the server-specified duration. Useful for probing or testing.

---

## Default Policy

The default policy returned by `cppgram::default_retry_policy()` is an
`ExponentialBackoffPolicy` with:
- `max_attempts = 5`
- `base_delay = 1s`
- `max_delay = 60s`
- `honour_flood_wait = true`

---

## Switching Policies

```cpp
// Switch mid-session
client.set_retry_policy(std::make_unique<cppgram::ExponentialBackoffPolicy>(
    10, std::chrono::seconds(2), std::chrono::minutes(2), true
));

// Reset to default
client.set_retry_policy(nullptr);

// Query current policy
const cppgram::RetryPolicy& pol = client.retry_policy();
std::cout << pol.max_attempts() << " max attempts\n";
```

---

## Custom Retry Policy

```cpp
class LinearBackoffPolicy : public cppgram::RetryPolicy {
    int max_;
    std::chrono::seconds step_;
public:
    LinearBackoffPolicy(int max, std::chrono::seconds step)
        : max_(max), step_(step) {}

    cppgram::RetryDecision on_failure(int attempt, int32_t code,
                                       std::string_view) const override {
        if (code == 400 || code == 401 || code == 403)
            return {false, {}};
        if (attempt >= max_)
            return {false, {}};
        return {true, step_ * attempt};
    }

    int max_attempts() const noexcept override { return max_; }
};

client.set_retry_policy(std::make_unique<LinearBackoffPolicy>(3, std::chrono::seconds(5)));
```

---

## MTProto DC Migration

DC migration errors (`303 DC_ID_MIGRATE_N`, `FILE_MIGRATE_N`, `PHONE_MIGRATE_N`) are
handled transparently by the transport layer **before** the retry policy is consulted.
They do not count as retry attempts.

---

## Interaction with Typed Errors

The retry layer inspects the numeric `code` and the textual `message` suffix of a
`cppgram::errors::RpcError`. After all retries are exhausted, the last exception is
re-thrown with its original type (`FloodWait`, `PeerFlood`, etc.).
