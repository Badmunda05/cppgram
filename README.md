# CppGram 2.0.0

[Release readiness](docs/release/READINESS.md) · [Build and verify packages](HOW_TO_RELEASE.md)

CppGram is a C++20 library for Telegram. Use the Bot API client for HTTP requests, long polling and webhooks. Use the MTProto client for native sessions, updates and file transfers.

## Install with APT or Termux pkg

### 1. Add the repository once

Run the same two commands in Termux and Linux. This registers CppGram’s signed package repository for all projects in that environment. You need Bash, curl and CA certificates. Review [apt.sh](apt.sh) before running it as your normal user. On Linux, the script uses sudo when needed.

```bash
curl -fsSL https://raw.githubusercontent.com/Badmunda05/cppgram/main/apt.sh -o ~/cppgram-apt.sh
bash ~/cppgram-apt.sh
```

### 2. Install CppGram

**Termux on Android** (ARM64 with APT)

```bash
pkg install cppgram
```

**Ubuntu 24.04 or Debian 13** (amd64 or arm64)

```bash
sudo apt install cppgram
```

### 3. Verify the installation

```bash
dpkg-query -W cppgram
```

This prints the installed package name and version. The package provides precompiled Bot API and MTProto libraries and CMake discovery. Development dependencies are installed as needed. Skip the manual SDK setup below. The [CMake example](#one-setup-per-user-and-environment) works unchanged. Applications still compile their own code. Media tools and voice engines are separate.

The helper pins the [2.0.0-1 snapshot](https://github.com/Badmunda05/cppgram/tree/apt-2.0.0-1) and verification key checksum. It uses a source-specific key and package preferences. To opt in to a future snapshot, fetch and run the updated helper before upgrading. To remove, use `pkg uninstall cppgram` or `sudo apt remove cppgram`, then `bash "$HOME/cppgram-apt.sh" --remove`. Existing user SDK installations are retained.

## Install the prebuilt SDK

### One setup per user and environment

Run these commands once on Ubuntu 24.04, Debian 13 or ARM64 Termux. The first downloads a standalone installer. Review it before running it. Use `--deps` to install the development tools and libraries with apt or pkg. Omit that flag if they are already installed.

```bash
curl -fsSL https://raw.githubusercontent.com/Badmunda05/cppgram/main/setup.sh -o "$HOME/cppgram-setup.sh"
bash "$HOME/cppgram-setup.sh" --deps
```

Each new CMake project can then link the SDK directly. No setup script belongs in the application repository.

```cmake
cmake_minimum_required(VERSION 3.20)
project(mybot LANGUAGES CXX)
find_package(CppGram CONFIG REQUIRED)
add_executable(mybot main.cpp)
target_compile_features(mybot PRIVATE cxx_std_20)
target_link_libraries(mybot PRIVATE cppgram::bot)
```

Use `cppgram::cppgram` for MTProto, or link both targets when needed. Build with `cmake -S . -B build && cmake --build build`. Only your application compiles. See [a minimal offline example](examples/installed/main.cpp).

The installer registers both package spellings in the current user's CMake registry without changing shell profiles. Run `bash "$HOME/cppgram-setup.sh" --unregister` to remove discovery entries and retain the files. For an update, download the current installer again, rerun it and relink the application. Termux, a Debian PRoot environment, and a new hosting container each have separate SDK installations. For ephemeral CI or containers that disable the registry, use the explicit prefix below. Bot-specific assets, FFmpeg and voice engines are separate.

### Manual setup with an explicit prefix

Check [SDK packages](https://github.com/Badmunda05/cppgram/releases/tag/sdk-2.0.0-r1) for your platform. Packages appear after offline consumer tests. Linux x64 and ARM64 target glibc 2.39+ with GCC 13 or newer. The Termux ARM64 package uses Android's libc++ and Bionic.

```bash
# Ubuntu 24.04 / Debian 13
sudo apt install build-essential cmake pkg-config curl ca-certificates nlohmann-json3-dev libcurl4-openssl-dev libsodium-dev libsqlite3-dev zlib1g-dev
# Or in Termux
# pkg install clang cmake pkg-config curl nlohmann-json libcurl libsodium libsqlite zlib mbedtls
bash install.sh
```

In your application, call `find_package(CppGram CONFIG REQUIRED)` and link the appropriate target below. Configure the application with `cmake -S . -B build -DCMAKE_PREFIX_PATH="$HOME/.local/share/cppgram/current"`. The installer downloads a static SDK, checks SHA-256 and platform, and atomically switches `current`. Linux packages include static Mbed TLS. Update with `git pull --ff-only && bash install.sh` and relink your application. Previous SDK directories remain available for rollback. If an asset is missing the installer stops without building from source. The SDK does not provide an Android NTgCalls engine.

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

### Connection pooling

Pooling is opt-in and header-only. Include `<cppgram/connection_pool.hpp>` for
`cppgram::DcConnectionPool<Session>`. Supply a factory that takes a positive DC ID and
returns a fresh `std::unique_ptr<Session>` for that DC. Scope each pool to one account,
authorization and proxy configuration. Never share a session file across concurrent clients.
The factory can run concurrently and must return a session suitable for the requesting thread.

- `auto lease = pool.acquire(dc);` gives exclusive access via `lease->`. Keep the lease alive
  through the operation. Do not retain pointers or references after release.
- The defaults are four slots overall, two per DC and 60 seconds of idle time.
  At capacity, the oldest idle connection can be replaced. A busy limit throws
  `cppgram::PoolBusy` immediately. In-flight creation counts against both limits.
- Release during exception unwinding discards a connection. Call `lease.invalidate()`
  if handling a broken transport inside the lease scope. The next acquisition can create
  a replacement. Generic operations are never replayed.
- Expired sessions close on acquisition or `prune()`. There is no cleanup thread.
  `close_idle()` releases all unused slots. `status()` reports busy and idle counts.
  Setting the idle timeout to zero disables retention.

For repeated authenticated CDN downloads, include `<cppgram/mtproto/public_cdn_pool.h>`:

```cpp
// master is an authenticated MtSession for this file DC and outlives downloads.
cppgram::PoolOptions limits;
limits.max_total = 2;
limits.max_per_dc = 1;
cppgram::mtproto::public_api::CdnDownloadPool downloads(master, api_id, limits);
downloads.download(location, size, temporary_output);
```

Keep the same pool across downloads and use it serially. Only dedicated CDN connections
are reused. Publish temporary output only after success. The first read on a reused
CDN session can reconnect once on a connection error. This standalone CDN path
connects directly and does not inherit ClientOptions proxies. Existing Client calls
and the one-shot download helper remain unchanged.

### Multiple accounts

Use [AccountManager](guides/MULTI_ACCOUNT.md) with the full MTProto client to register separate sessions, select a client, inspect connection status and release idle clients. Include `<cppgram/account_manager.hpp>` only where needed.

### MTProto shortcuts

Use `send_dice`, `set_slow_mode` and `set_chat_permissions` for common actions. A bot can call `client.send_game(chat, "demo_game")` with its registered short name. User accounts can inspect pending messages with `get_scheduled_messages` and publish selected IDs immediately with `client.send_scheduled_messages(chat, {7, 8})`.

For a method without a wrapper, construct the generated request and pass it to a connected client. For example, `auto dc_config = client.invoke(cppgram::mtproto::tl::functions::help_getConfig{});` returns the typed configuration.

See the [Linux NTgCalls audio example](examples/live_tests/ntgcalls), [voice engine adapter](examples/ntgcalls_integration_outline.cpp) and [session backend interface](include/cppgram/session_backend.hpp).

See the [consumer examples](examples/consumer) and [Bot API examples](examples/botapi105) for complete projects.

## Test a real Telegram connection

The [live checks](docs/release/LIVE-VALIDATION.md) use a test bot, create temporary sessions and send messages only during the opt-in private chat test. Run them separately from CI. Never commit a token, API hash, session or private chat transcript. See the [security policy](SECURITY.md) for reporting issues.

## Platform checks

[Platform checks](.github/workflows/platforms.yml) builds and installs the Bot API SDK on Windows x64, macOS ARM64 and Linux ARM64. A separate consumer verifies the installed package with a fake transport. The coroutine and pool checks compile from source. Linux ARM64 also builds the full client and runs the async, features and CDN offline suites. These checks require no Telegram account. Windows and macOS full MTProto support is outside this matrix.

## Documentation

- [Release notes](RELEASE_NOTES.md) and [known limitations](KNOWN_LIMITATIONS.md)
- [Authentication](guides/AUTHENTICATION.md) and [session encryption](guides/SESSION_ENCRYPTION.md)
- [Event filters](docs/advanced/EVENTS_FILTERS.md), [pagination](docs/advanced/PAGINATION.md) and [streaming](docs/advanced/STREAMING.md)
- [Source packaging](HOW_TO_RELEASE.md) and [schema verification](schema/README.md)

## Licensing

Original CppGram code is available under the [MIT License](LICENSE). Third-party materials retain their own terms. Read [NOTICE](NOTICE), the [dependency list](LICENSES/THIRD-PARTY-DEPENDENCIES.md) and the [distribution review](docs/independence/CURRENT_LICENSE_SCOPE.md) before redistributing generated headers, a populated checkout or binaries.

### Manual file route validation (Linux / WSL)

Stop other instances using your test bot. From a private terminal, run
`JOBS=1 bash tools/validate_live.sh --file "/absolute/path/to/document.bin"`.
Use your own non-sensitive, unmodified document (1 byte to 64 MiB). Enter credentials
only at the hidden prompts. Send it as a file or forward the original to the bot's
private chat, then **reply to that document** with the one-time command shown.
The file and reply remain in Telegram. The script uses a private temporary directory
and removes local test sessions and downloaded data on exit.

- `file_routes` compares every byte with the supplied file. Exit 0 means this comparison passed.
- `cross_dc` passes only after a distinct file DC accepts authorization for the same bot and serves the matching file.
- `cdn` passes only when every byte came from verified CDN ranges. Direct downloads and
  master fallback are reported separately as SKIP. A skipped route remains untested.
  Telegram chooses the route. To try another route, use a different existing document.
- The file check is explicit and excluded from `all`. It uses a dedicated non-proxied
  file-DC client when needed. It does not change the default download path.

### Check several Telegram documents in one login

Run `JOBS=1 bash tools/validate_live.sh --scan 3` (choose 1–5). Forward different
non-sensitive documents you have permission to use to the test bot's private chat.
Reply to each in order using the fresh command printed for that document. Use the
same chat throughout. The script allows five minutes per requested document in
total and stops early once both routes have been verified. Telegram messages remain.

Each accepted file (1 byte–64 MiB) is read twice. The second read requests the file
directly from its file DC with CDN disabled and compares every byte. This checks
agreement between downloads. Use `--file PATH` for comparison with a local original.
A zero count for a route means it is still unverified. Forwarding an existing document
preserves the opportunity to test another DC, but Telegram decides the actual route.

### Small Linux deployments and HTTP performance

Keep a single Bot API client alive for repeated calls. Each curl transport retains at most
one idle handle with a two-connection cache. Overlapping requests use separate handles.
The transport reads multipart files directly from the request's existing buffers during
the synchronous send, including rewinds. The high-level request still holds the file in memory.

For a clean Bot API SDK build on a development machine, try the optional unity build:

```bash
cmake -S . -B build-bot-fast -DCMAKE_BUILD_TYPE=MinSizeRel -DCPPGRAM_BUILD_FULL=OFF -DCPPGRAM_BUILD_BOTAPI105=ON -DCPPGRAM_UNITY_BUILD=ON
cmake --build build-bot-fast --target cppgram_botapi105 --parallel 1
```

Unity builds can increase compiler peak memory and the cost of rebuilding one changed source.
Leave unity off on memory-limited builders. Reuse the installed SDK for subsequent bot
builds. ShizuMusic and other voice clients still need the full MTProto build.
Compile outside the runtime container when practical and deploy compatible binaries with
their runtime libraries. Measure the complete bot under load before choosing a hosting plan.

To check the HTTP transport on Linux with Python 3, C++20 and libcurl development headers:

```bash
mkdir -p build
g++ -std=c++20 -Os -pthread -Iinclude bench/http_loopback.cpp src/botapi105/transport_curl.cpp -lcurl -o build/http_loopback
python3 bench/http_loopback.py build/http_loopback
```

The local server checks JSON, a 16 MiB binary multipart upload, a download, simultaneous
calls, cancellation and response limits. Timings are in microseconds. Peak RSS is for the
client process in KiB. This uses loopback HTTP only, without Telegram, TLS or credentials.

### Linux stability checks

Run `bash tools/check_stability.sh` with Python 3, g++ (C++20) and libcurl
development headers installed. Run `bash tools/check_stability.sh --sanitize`
to enable address, leak and undefined behavior checks. Use a Linux environment
that allows LeakSanitizer to inspect its process. No bot credentials are required.

The suite runs the HTTP benchmark and checks 16,000 pool acquisition attempts across
eight workers, 1,000 HTTP requests across four workers and 20 interrupted downloads
followed by fresh successful requests. PoolBusy is expected under contention.
It checks that every session is released, failed downloads preserve the destination
and failed renames leave no partial file. The disconnects use a local HTTP server.
Live Telegram reconnect and CDN routing require separate live tests.
