# Lazy Pagination

**Branch:** `advanced-client-api`

---

## Overview

`LazyRange<T>` provides a C++20 input-iterator-based lazy paginated range over Telegram
collections. Pages are fetched on demand; memory usage is bounded to one page at a time.

---

## Available Ranges

| Method | Element type | Description |
|--------|-------------|-------------|
| `client.iter_messages(peer, limit)` | `Message` | Messages newest-first |
| `client.iter_dialogs(limit)` | `Dialog` | All dialogs/chats |
| `client.iter_participants(peer, limit)` | `ChatMember` | Channel/group members |
| `client.iter_admin_log(peer, limit)` | `AdminLogEvent` | Admin log entries |
| `client.iter_profile_photos(peer, limit)` | `Photo` | Profile photos |

All `limit` parameters are optional and default to unlimited (fetch all pages).

---

## Basic Usage

```cpp
#include <cppgram/pagination.hpp>

// Range-based for — fetches one page at a time
for (const cppgram::Message& msg : client.iter_messages(peer)) {
    if (msg.text.find("invoice") != std::string::npos) {
        process(msg);
    }
}

// Early exit — pages beyond the break point are never fetched
for (const cppgram::Dialog& dlg : client.iter_dialogs(100)) {
    if (is_target(dlg)) break;
}
```

---

## Collecting to a Vector

```cpp
// Use std::ranges::to (C++23) or a manual loop:
std::vector<cppgram::Message> messages;
for (auto& m : client.iter_messages(peer, 500))
    messages.push_back(m);
```

---

## LazyRange Template

```cpp
template <typename T>
class LazyRange {
public:
    // Fetcher signature: (int offset) → PageResult<T>
    // PageResult<T>: { std::vector<T> items; bool has_more; }
    using Fetcher = std::function<PageResult<T>(int offset)>;

    explicit LazyRange(Fetcher fetcher, std::optional<int> limit = std::nullopt);

    struct Iterator { /* C++20 input iterator */ };
    Iterator begin();
    std::default_sentinel_t end();
};
```

---

## Writing a Custom Paginator

```cpp
// Paginate a custom API endpoint
auto range = cppgram::LazyRange<MyItem>(
    [&](int offset) -> cppgram::PageResult<MyItem> {
        auto page = fetch_page(offset, /*page_size=*/50);
        return { std::move(page.items), page.has_next };
    },
    /*limit=*/200
);

for (const MyItem& item : range) {
    process(item);
}
```

---

## Performance Notes

- Default page size is 100 items (Telegram server limit for most endpoints).
- `iter_participants` on large channels (~1M+ members) will take O(members/100) round-trips.
- Use `limit` to cap fetching when you don't need all results.
- `LazyRange` is move-only; do not copy it.
