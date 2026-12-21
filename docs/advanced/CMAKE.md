# CMake Integration

**Branch:** `advanced-client-api`

---

## Building the Library

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 1
```

### Key CMake Options

| Option | Default | Description |
|--------|---------|-------------|
| `CPPGRAM_GENERATOR_ONLY` | `OFF` | Build only the TL codegen tool |
| `CPPGRAM_BUILD_TESTS` | `ON` | Build the GTest regression suite |
| `CPPGRAM_BUILD_EXAMPLES` | `ON` | Build example programs |
| `CPPGRAM_INSTALL` | `ON` | Install headers and libs |
| `CMAKE_BUILD_TYPE` | (not set) | `Release`, `Debug`, `RelWithDebInfo` |

---

## Generator-Only Build

The `cppgram_tl_codegen` target is always available, regardless of `CPPGRAM_GENERATOR_ONLY`.
When set to `ON`, **only** that target is configured — all `find_package` calls for
OpenSSL, SQLite, and GTest are skipped, and no library or test targets are created.

```sh
# Build only the TL code generator (no library dependencies needed)
cmake -B build -DCPPGRAM_GENERATOR_ONLY=ON
cmake --build build --target cppgram_tl_codegen --parallel 1
```

This is useful in CI pipelines where you want to validate schema changes without a full
toolchain, or on platforms where OpenSSL/SQLite are not available.

---

## FetchContent Integration

```cmake
include(FetchContent)
FetchContent_Declare(
    cppgram
    GIT_REPOSITORY https://github.com/example/cppgram.git
    GIT_TAG        advanced-client-api
)
FetchContent_MakeAvailable(cppgram)

target_link_libraries(my_app PRIVATE cppgram::cppgram)
```

---

## `find_package` Integration (after install)

```cmake
find_package(cppgram REQUIRED)
target_link_libraries(my_app PRIVATE cppgram::cppgram)
```

---

## Source Layout

```
CMakeLists.txt          # Root: library + tests + examples + install
src/
  pagination.cpp        # LazyRange fetchers
  conversation.cpp      # Conversation RAII + Client wiring
  message_handle.cpp    # NetworkMessageHandle methods
  peer_cache.cpp        # SQLite-backed PeerCache
  session_backend.cpp   # ISessionBackend + MemorySessionBackend + SqliteSessionBackend
  stream.cpp            # StreamDownload iterator
  stream_client.cpp     # Client-side stream wiring + file_ref_from
  retry.cpp             # ExponentialBackoffPolicy + Client::set_retry_policy
include/cppgram/
  pagination.hpp
  conversation.hpp
  events.hpp
  message_handle.hpp
  filters.h
  peer_cache.hpp
  session_backend.hpp
  stream.hpp
  retry.hpp
  raw.hpp
tests/
  features/
    advanced_phase_a_test.cpp   # Typed RPC errors
    advanced_phase_b_test.cpp   # Pagination + handles + events + filters
    advanced_phase_c_test.cpp   # PeerCache + sessions + streaming
    advanced_phase_d_test.cpp   # Retry policy
```

---

## Compiler Requirements

- C++20 (concepts, ranges, `std::optional`, `std::variant`, `std::condition_variable`)
- GCC ≥ 10 or Clang ≥ 12 or MSVC ≥ 19.29
- CMake ≥ 3.21

---

## Dependencies

| Library | Version | Purpose |
|---------|---------|---------|
| OpenSSL | ≥ 1.1.1 | MTProto encryption |
| SQLite3 | ≥ 3.35 | Session + peer cache |
| GTest | ≥ 1.11 | Regression tests (optional) |
