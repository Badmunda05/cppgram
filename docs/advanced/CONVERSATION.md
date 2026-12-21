# Conversation Manager

**Branch:** `advanced-client-api`

---

## Overview

`Conversation` is a RAII scoped object that tracks an interactive exchange with one peer.
It registers a subscription in the `Client`'s internal message dispatcher, optionally
filters responses, blocks with a timeout, and cleans up automatically on destruction.

---

## Acquiring a Conversation

```cpp
#include <cppgram/conversation.hpp>

// Always scoped — deregisters automatically when it goes out of scope.
auto conv = client.conversation(peer);
```

The returned `Conversation` is **move-only**. Do not copy it.

---

## Sending and Waiting

```cpp
conv.send_message("What is your name?");

auto reply = conv.wait_response(std::chrono::seconds(30));
if (reply) {
    // reply is std::optional<Message>
    std::cout << "Got: " << reply->text << "\n";
} else {
    std::cout << "Timed out\n";
}
```

---

## Filtered Wait

Pass any `filters::MessageFilter` to discard non-matching responses:

```cpp
#include <cppgram/filters.h>

auto text_reply = conv.wait_response(
    cppgram::filters::text(),
    std::chrono::seconds(60)
);

auto media_reply = conv.wait_response(
    cppgram::filters::media(),
    std::chrono::minutes(5)
);
```

---

## Cancellation

```cpp
// From another thread or signal handler:
conv.cancel();

// wait_response() returns std::nullopt immediately after cancel().
```

---

## Multi-Turn Dialogue

```cpp
auto conv = client.conversation(peer);
conv.send_message("What city are you in?");
auto city = conv.wait_response(std::chrono::seconds(60));

if (city) {
    conv.send_message("What's the weather like in " + city->text + "?");
    auto weather = conv.wait_response(std::chrono::seconds(60));
    if (weather) report(weather->text);
}
// conv destructor deregisters the subscription
```

---

## Implementation Details

- `Client::conversation()` atomically increments an internal counter and stores a
  `ConvSubscription{id, peer, weak_ptr<Conversation>}`.
- Incoming messages pass through `Client::dispatch_to_conversations()` which checks
  `msg.chat.id == sub.peer.id` and calls `conv.on_message(msg)`.
- `on_message()` stores the message under a mutex and calls `notify_all()` on a
  `std::condition_variable`.
- `wait_response()` acquires a `std::unique_lock` and calls `cv_.wait_for(lock, timeout,
  pred)`. The predicate is false while `pending_message_` is empty or the filter rejects
  the stored message.
- The `~Conversation()` destructor calls `Client::deregister_conversation(subscription_id_)`.

---

## Thread Safety

- `Conversation` itself is **not** thread-safe. Use one `Conversation` per thread, or
  protect concurrent access with an external mutex.
- Multiple concurrent `Conversation` objects on **different peers** are fully independent
  and thread-safe relative to each other.
- `cancel()` is safe to call from any thread.
