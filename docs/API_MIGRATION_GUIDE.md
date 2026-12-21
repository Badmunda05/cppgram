# CppGram API Migration Guide

**From:** `main` / `v1.0.0` (tgbot-cpp-derived Bot API layer)  
**To:** `public-api-modernization` (independent Bot API 10.5 + stable `.hpp` headers)  
**Date:** 2026-12-04

---

## Overview

The `public-api-modernization` branch introduces two changes consumers must address:

1. **The inherited tgbot-cpp Bot API layer is gone.** Anything in `cppgram::bot::` from the old
   layer (specifically `Bot`, `Api`, `TgException`, `TgLongPoll`, `Message`, etc.) is replaced by
   the independent Bot API 10.5 layer in `cppgram::botapi105::` — or its stable alias `cppgram::bot::`.
2. **New stable `.hpp` headers.** Use `<cppgram/bot.hpp>` and friends instead of internal `.h` paths.

---

## 1. Include path changes

| Old (removed) | New (stable) | Notes |
|---|---|---|
| `#include "cppgram/bot/TgException.h"` | `#include <cppgram/errors.hpp>` | `cppgram::bot::ApiError` replaces `TgException` |
| `#include "cppgram/bot.h"` | `#include <cppgram/bot.hpp>` | Stable entry point |
| `#include "cppgram/botapi105/botapi105.h"` | `#include <cppgram/bot.hpp>` | Stable alias |
| `#include "cppgram/botapi105/errors.h"` | `#include <cppgram/errors.hpp>` | |
| `#include "cppgram/types.h"` | `#include <cppgram/types.hpp>` | |
| `#include "cppgram/filters.h"` | `#include <cppgram/filters.hpp>` | |
| `#include "cppgram/client.h"` | `#include <cppgram/client.hpp>` | MTProto client |

For Bot-API-only builds it is sufficient to include `<cppgram/cppgram.hpp>` (umbrella).

---

## 2. Type / class changes

### Error handling

```cpp
// BEFORE (removed)
#include "cppgram/bot/TgException.h"
try {
    // …
} catch (const cppgram::bot::TgException& e) {
    std::printf("code: %d\n", static_cast<int>(e.errorCode));
}

// AFTER (stable public API)
#include <cppgram/errors.hpp>
try {
    // …
} catch (const cppgram::bot::ApiError& e) {
    std::printf("code: %d, msg: %s\n", e.code(), e.what());
} catch (const cppgram::bot::NetworkError& e) {
    std::printf("network error: %s\n", e.what());
}
```

### Bot lifecycle

```cpp
// BEFORE (removed — tgbot-cpp API)
#include "cppgram/bot.h"
cppgram::bot::Bot bot{token};
bot.getEvents().onCommand("start", [&bot](std::shared_ptr<cppgram::bot::Message> msg) {
    bot.getApi().sendMessage(msg->chat->id, "Hello!");
});
cppgram::bot::TgLongPoll lp{bot};
while (true) lp.start();

// AFTER (independent Bot API 10.5 — stable public headers)
#include <cppgram/bot.hpp>
cppgram::bot::BotOptions opts;
opts.client.token = std::getenv("BOT_TOKEN");
cppgram::bot::Bot bot{std::move(opts)};
bot.dispatcher().on_command("start", [&bot](const cppgram::bot::Message& msg) {
    bot.client().send_message(msg.chat.id, "Hello!");
});
bot.run_polling();   // blocks until stop() is called
```

### Message types

```cpp
// BEFORE
std::shared_ptr<cppgram::bot::Message> msg   // shared_ptr

// AFTER
const cppgram::bot::Message& msg             // const reference — no heap allocation
```

### CMake `target_link_libraries`

```cmake
# BEFORE (removed)
target_link_libraries(myapp PRIVATE cppgram::cppgram)
# (cppgram::botapi was an alias for the now-removed tgbot-cpp layer)

# AFTER — Bot API only
target_link_libraries(myapp PRIVATE cppgram::bot)

# AFTER — MTProto only
target_link_libraries(myapp PRIVATE cppgram::mtproto)

# AFTER — full library (Bot API + MTProto)
target_link_libraries(myapp PRIVATE cppgram::cppgram)
```

---

## 3. Version checks

```cpp
#include <cppgram/version.hpp>

// Compile-time checks (recommended in consumers)
static_assert(CPPGRAM_VERSION_MAJOR == 1);
static_assert(CPPGRAM_BOT_API_MAJOR == 10 && CPPGRAM_BOT_API_MINOR == 5);
static_assert(CPPGRAM_MTPROTO_LAYER == 233);

// Runtime string
std::printf("CppGram %s\n", cppgram::kVersionString.data());
```

---

## 4. Filters

```cpp
// New in public-api-modernization
#include <cppgram/filters.hpp>
using namespace cppgram::filters;

auto f = command("start") && is_human_message();
bot.dispatcher().on_message(f, [](const cppgram::bot::Message& m) { … });
```

---

## 5. Media uploads

```cpp
#include <cppgram/media.hpp>
// Local file:
bot.client().send_photo(chat_id, cppgram::media::LocalFile{"/tmp/photo.jpg"});
// URL:
bot.client().send_photo(chat_id, cppgram::media::RemoteUrl{"https://example.com/img.jpg"});
// file_id:
bot.client().send_photo(chat_id, cppgram::media::FileId{previously_uploaded_id});
```

---

## 6. Proxy configuration

```cpp
#include <cppgram/proxy.hpp>
cppgram::ProxyConfig proxy;
proxy.url = "socks5://user:pass@127.0.0.1:1080";

cppgram::bot::BotOptions opts;
opts.client.proxy = proxy.url;
// For MTProto:
cppgram::Client mtproto_client;
mtproto_client.set_proxy(proxy);
```

---

## 7. What is NOT changed

- MTProto engine (`src/mtproto/`, `include/cppgram/mtproto/`) — identical to `final-independent-implementation`
- MTProto layer number — 233
- TL schema — TDLib BSL-1.0 source, commit `23383aef`
- mbedTLS + libsodium crypto backend — unchanged
- `CPPGRAM_BUILD_FULL`, `CPPGRAM_BUILD_MTPROTO`, `CPPGRAM_BUILD_BOTAPI105` CMake options — unchanged

---

## 8. Removed symbols (breaking changes)

| Symbol | Reason | Replacement |
|---|---|---|
| `cppgram::bot::TgException` | tgbot-cpp derivative, removed | `cppgram::bot::ApiError` |
| `cppgram::bot::TgLongPoll` | tgbot-cpp derivative, removed | `cppgram::bot::Bot::run_polling()` |
| `cppgram::bot::Bot::getEvents()` | tgbot-cpp API | `cppgram::bot::Bot::dispatcher()` |
| `cppgram::bot::Bot::getApi()` | tgbot-cpp API | `cppgram::bot::Bot::client()` |
| `cppgram_botapi` CMake target | tgbot-cpp target, removed | `cppgram::bot` (= botapi105) |
| `CPPGRAM_BUILD_BOTAPI` CMake option | removed | `CPPGRAM_BUILD_BOTAPI105` |
| `CPPGRAM_LEGACY_BOT_COMPAT` define | removed | (no replacement) |
