# Typed Events and Filters

**Branch:** `advanced-client-api`

---

## Overview

The `events.hpp` header provides strongly-typed event structs that wrap the existing
message/update types and carry a `Client&` back-reference for inline replies. The
`filters.h` header provides composable predicates for narrowing which updates trigger
a handler.

---

## Event Types

### `NewMessageEvent`

```cpp
struct NewMessageEvent {
    Client&        client;
    const Message& message;

    PeerRef peer() const { return message.chat; }
    bool    is_outgoing() const { return message.outgoing; }
};
```

### `MessageEditedEvent`

```cpp
struct MessageEditedEvent {
    Client&        client;
    const Message& message;
};
```

### `MessageDeletedEvent`

```cpp
struct MessageDeletedEvent {
    Client&              client;
    PeerRef              chat;
    std::vector<int32_t> message_ids;
};
```

### `AlbumEvent`

```cpp
struct AlbumEvent {
    Client&                 client;
    std::vector<Message>    messages;   // All grouped_id members
    PeerRef                 chat;
};
```

### `ChatActionEvent`

```cpp
struct ChatActionEvent {
    Client&     client;
    PeerRef     chat;
    int64_t     user_id;
    std::string action_type;   // "typing", "upload_photo", etc.
};
```

### `ChatMemberUpdatedEvent`

```cpp
struct ChatMemberUpdatedEvent {
    Client&     client;
    PeerRef     chat;
    int64_t     user_id;
    std::string old_status;
    std::string new_status;
};
```

---

## Registering Handlers

```cpp
#include <cppgram/events.hpp>

client.on_new_message([](const cppgram::NewMessageEvent& e) {
    if (e.message.text == "ping") {
        e.client.send_message(e.peer(), "pong");
    }
});

client.on_message_edited([](const cppgram::MessageEditedEvent& e) {
    std::cout << "Edited: " << e.message.text << "\n";
});

client.on_message_deleted([](const cppgram::MessageDeletedEvent& e) {
    std::cout << e.message_ids.size() << " messages deleted\n";
});

client.on_album([](const cppgram::AlbumEvent& e) {
    std::cout << "Album with " << e.messages.size() << " items\n";
});

client.on_chat_action([](const cppgram::ChatActionEvent& e) {
    std::cout << e.user_id << " is " << e.action_type << "\n";
});

client.on_chat_member_updated([](const cppgram::ChatMemberUpdatedEvent& e) {
    std::cout << e.user_id << ": " << e.old_status << " → " << e.new_status << "\n";
});
```

---

## Filters

Filters are `std::function<bool(const Message&)>` predicates:

```cpp
#include <cppgram/filters.h>

// Built-in filters
filters::text()          // Message has non-empty text
filters::media()         // Message has media attachment
filters::command()       // Message text starts with /
filters::command("start") // Message text is /start
filters::from_user(id)   // From specific user
filters::in_chat(id)     // From specific chat
filters::private_chat()  // Is a private (DM) chat
filters::group_chat()    // Is a group or supergroup
filters::channel()       // Is a channel post
filters::forwarded()     // Message is forwarded
filters::reply()         // Message is a reply
filters::regex(pattern)  // Text matches regex

// Compose with logical operators
auto filter = filters::text() & filters::private_chat();
auto either = filters::command("help") | filters::command("start");
auto negated = !filters::forwarded();
```

### Using Filters with Handlers

```cpp
client.on_message(filters::command("help"), [](const Message& msg, Client& c) {
    c.send_message(msg.chat, "Help text here");
});
```

### Using Filters with Conversation

```cpp
auto conv = client.conversation(peer);
auto reply = conv.wait_response(filters::text(), std::chrono::seconds(30));
```

---

## `filters::MessageFilter` Type Alias

```cpp
namespace cppgram::filters {
    using MessageFilter = ::cppgram::Filter;
}
```

This alias is used in `Conversation::wait_response` signatures and anywhere a callable
filter is accepted.
