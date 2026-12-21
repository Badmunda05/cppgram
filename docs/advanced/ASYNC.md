# Async and Threading Model

**Branch:** `advanced-client-api`

---

## Overview

CppGram's core transport is synchronous (blocking I/O on a dedicated network thread).
The high-level `Client` API is callable from any thread, with internal mutexes guarding
shared state. This document describes the threading model and how to integrate CppGram
into async frameworks.

---

## Threading Model

```
┌─────────────────────────────────────────────────────────┐
│  User threads (any number)                              │
│  client.send_message(...)   client.get_messages(...)    │
│               │                        │                │
│               └────────── lock ────────┘                │
│                           │                             │
│                    MTProto dispatch                     │
│                           │                             │
│               ┌───── network thread ──────┐             │
│               │   recv loop / TLS I/O     │             │
│               └───────────────────────────┘             │
│                           │                             │
│                    update dispatcher                    │
│          ┌────────────────┼────────────────┐            │
│   on_message()   on_new_message()   conversations       │
└─────────────────────────────────────────────────────────┘
```

- **Network thread:** One per `Client` instance. Runs the MTProto receive loop.
- **User threads:** Any number; each call acquires the client mutex.
- **Update handlers:** Dispatched on the network thread — keep them fast or dispatch to
  a thread pool.

---

## Handler Execution Context

All `on_message`, `on_new_message`, `on_album`, etc. handlers are called **on the network
thread**. Blocking inside a handler (network I/O, long computation) stalls the receive
loop and delays all further updates.

```cpp
// BAD — blocks the network thread for 30s
client.on_new_message([](const cppgram::NewMessageEvent& e) {
    std::this_thread::sleep_for(std::chrono::seconds(30)); // DON'T
});

// GOOD — dispatch to a thread pool
client.on_new_message([&pool](const cppgram::NewMessageEvent& e) {
    // Copy what you need; don't capture the reference past this scope
    auto msg = e.message;
    auto peer = e.peer();
    pool.post([msg, peer, &e]() mutable {
        process(msg, peer);
    });
});
```

---

## Integration with `std::async` / `std::future`

```cpp
// Kick off a reply in a detached async task
client.on_new_message([](const cppgram::NewMessageEvent& e) {
    if (e.message.text == "slow") {
        // Capture by value — event& is only valid during the handler call
        Client* c = &e.client;
        PeerRef peer = e.peer();
        std::async(std::launch::async, [c, peer]() {
            std::this_thread::sleep_for(std::chrono::seconds(2));
            c->send_message(peer, "Done");
        });
    }
});
```

---

## Integration with Asio (or Any Executor)

```cpp
// Post work onto an Asio strand to serialize access
auto strand = asio::make_strand(io_ctx);
client.on_new_message([&strand, &client](const cppgram::NewMessageEvent& e) {
    auto msg = e.message;
    auto peer = e.peer();
    asio::post(strand, [&client, msg, peer]() {
        client.send_message(peer, "echo: " + msg.text);
    });
});
io_ctx.run();
```

---

## `Conversation::wait_response` and Thread Blocking

`wait_response()` blocks the **calling thread** via `std::condition_variable::wait_for`.
Never call `wait_response()` from inside an update handler (that IS the network thread).
Create a conversation and wait from a **user thread**:

```cpp
// In a separate thread:
std::thread([&client, peer]() {
    auto conv = client.conversation(peer);
    conv.send_message("Say something");
    auto reply = conv.wait_response(std::chrono::seconds(60));
}).detach();
```

---

## `Client` Instance Count

Each `Client` instance owns one network thread. Running many concurrent accounts requires
one `Client` per account. There is no shared background thread pool across instances.
