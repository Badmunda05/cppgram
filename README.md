# CppGram 2.0.0

CppGram is a C++20 library for Telegram. Use the Bot API client for HTTP requests, long polling and webhooks. Use the MTProto client for native sessions, updates and file transfers.

| Interface | CMake target | Where to start |
|---|---|---|
| Bot API 10.5 | `cppgram::botapi105` | [Echo bot](examples/botapi105/echobot/main.cpp) |
| Webhooks | `cppgram::botapi105_webhook` | [Webhook example](examples/botapi105/echobot-webhook-server/main.cpp) |
| Full client, MTProto Layer 233 | `cppgram::cppgram` | [Client options](examples/minimal_api/minimal_api.cpp) |
| Standalone MTProto | `cppgram::mtproto` | [Session storage](guides/SESSIONS.md) |

The targets available to a consumer depend on the selected CMake options. See the [migration guide](docs/release/MIGRATION-FROM-1.0.md) before upgrading from 1.x.

## Choose an SDK build

[Install one SDK](docs/distribution/INSTALL.md) for bots, MTProto clients or both. The guide includes local Debian packaging, a release-only vcpkg overlay and a [Render webhook example](examples/render). For a Bot API application, build only the HTTP client with C++20, CMake, libcurl and nlohmann/json. This skips MTProto schema generation, SQLite and libsodium.

```bash
cmake -S . -B build-bot -DCMAKE_BUILD_TYPE=MinSizeRel -DCPPGRAM_BUILD_FULL=OFF -DCPPGRAM_BUILD_BOTAPI105=ON
cmake --build build-bot --parallel 1
cmake --install build-bot --prefix "$HOME/.local/cppgram-bot"
```

## Build the combined SDK on Linux or WSL

Use a writable source directory, a C++20 compiler, CMake 3.16 or newer, Python 3.8 or newer and pkg-config. Install development packages for libcurl, nlohmann/json, libsodium and SQLite. The full client also needs zlib and Mbed TLS 3.6.x with its CMake configuration. Install GoogleTest to run tests.

The first configure downloads two hash-pinned schema inputs. For an offline build, prepare the [schema cache](schema/README.md) first. No Telegram account is needed to compile or run the offline tests.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=MinSizeRel \
  -DCPPGRAM_BUILD_FULL=ON -DCPPGRAM_BUILD_BOTAPI105=ON \
  -DCPPGRAM_BUILD_BOTAPI105_WEBHOOK=ON -DCPPGRAM_WEBHOOK_POSIX=ON \
  -DENABLE_TESTS=ON
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

On memory-constrained machines use `--parallel 1`. To build the standalone MTProto target as well, set `-DCPPGRAM_BUILD_MTPROTO=ON`. The alternative Boost webhook listener requires Boost headers.

## Use CppGram in a CMake project

Install the build into a local prefix.

```bash
cmake --install build --prefix "$HOME/.local/cppgram"
```

Pass `-DCMAKE_PREFIX_PATH="$HOME/.local/cppgram"` when configuring the consuming project. To link an existing executable named `my_bot`, add these lines after its `add_executable` call.

```cmake
find_package(CppGram 2.0 CONFIG REQUIRED COMPONENTS botapi105)
target_link_libraries(my_bot PRIVATE cppgram::botapi105)
```

### Flood waits and proxies

The MTProto client already retries short flood waits subject to the request deadline and attempt limit.
Adjust `ClientOptions::retry` or use `Client::set_retry_policy`. See [proxy routing](guides/PROXIES.md).

For HTTP Bot API calls, enable bounded retries before constructing the client. Rebuild the library and applications together because the configuration layout has changed.

```cpp
cppgram::botapi105::ClientConfig config;
config.token = token;
config.flood_wait = cppgram::botapi105::FloodWaitPolicy{};
cppgram::botapi105::Client bot(config);
```

This allows three total attempts and 60 seconds of cumulative waiting per call. Only an explicit Telegram 429 with a valid `retry_after` can trigger a replay. Network failures propagate to the caller. Leave the policy unset to receive the first error. Long polling manages its own `getUpdates` backoff. Call `request_stop()` to interrupt a wait.

### Coroutines

`async::Task<T>` starts on first await, `run_inline` or `spawn`. Consume each task once. A repeated await or a second run throws `std::logic_error`, including after a failed run.

```cpp
#include <cppgram/task.h>

cppgram::async::Task<int> compute(int input) {
    using namespace cppgram::async;
    int value = co_await defer([input] { return input * 2; });
    co_await cancellation_point();
    co_return value + 1;
}
```

Start the example with `cppgram::async::Runner runner;` and `auto result = cppgram::async::spawn(runner, compute(20));`. Call `result.cancel()` to request cancellation or `result.get()` to wait for the result.

`defer` owns its callable by value, including move-only captures. Reference captures must remain valid until execution finishes. It checks cancellation before invoking the callable. A callable requiring one `std::stop_token` receives the enclosing token. Use `co_await cancellation_point()` between steps to throw `cppgram::errors::CancelledError` on a stop request. Tasks run inline on their current worker. Blocking work still occupies that worker, and cancellation is cooperative.

### Multiple accounts

Use [AccountManager](guides/MULTI_ACCOUNT.md) with the full MTProto client to register separate sessions, select a client, inspect connection status and release idle clients. Include `<cppgram/account_manager.hpp>` only where needed.

### MTProto shortcuts

Use `send_dice`, `set_slow_mode` and `set_chat_permissions` for common actions. A bot can call `client.send_game(chat, "demo_game")` with its registered short name. User accounts can inspect pending messages with `get_scheduled_messages` and publish selected IDs immediately with `client.send_scheduled_messages(chat, {7, 8})`.

For a method without a wrapper, construct the generated request and pass it to a connected client. For example, `auto dc_config = client.invoke(cppgram::mtproto::tl::functions::help_getConfig{});` returns the typed configuration.

See the [Linux NTgCalls audio example](examples/live_tests/ntgcalls), [voice engine adapter](examples/ntgcalls_integration_outline.cpp) and [session backend interface](include/cppgram/session_backend.hpp).

See the [consumer examples](examples/consumer) and [Bot API examples](examples/botapi105) for complete projects.

## Test a real Telegram connection

The [live checks](docs/release/LIVE-VALIDATION.md) use a test bot, create temporary sessions and send messages only during the opt-in private chat test. Run them separately from CI. Never commit a token, API hash, session or private chat transcript. See the [security policy](SECURITY.md) for reporting issues.

## Documentation

- [Release notes](RELEASE_NOTES.md) and [known limitations](KNOWN_LIMITATIONS.md)
- [Authentication](guides/AUTHENTICATION.md) and [session encryption](guides/SESSION_ENCRYPTION.md)
- [Event filters](docs/advanced/EVENTS_FILTERS.md), [pagination](docs/advanced/PAGINATION.md) and [streaming](docs/advanced/STREAMING.md)
- [Source packaging](HOW_TO_RELEASE.md) and [schema verification](schema/README.md)

## Licensing

Original CppGram code is available under the [MIT License](LICENSE). Third-party materials retain their own terms. Read [NOTICE](NOTICE), the [dependency list](LICENSES/THIRD-PARTY-DEPENDENCIES.md) and the [distribution review](docs/independence/CURRENT_LICENSE_SCOPE.md) before redistributing generated headers, a populated checkout or binaries.
