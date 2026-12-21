# Platform and portability

## Verified for this release

| Platform | Compiler | Build | Tests | Evidence |
|---|---|---|---|---|
| Linux x86_64 (Ubuntu 24.04) | GCC 13.3.0, C++20, Release | PASS | `ctest`: 722 of 722 | `reports/evidence/build-gcc.txt`, `reports/evidence/ctest-gcc.txt` |
| Linux x86_64 (Ubuntu 24.04) | Clang 18.1.3, C++20, Release | PASS | `ctest`: 722 of 722 | `reports/evidence/build-clang.txt`, `reports/evidence/ctest-clang.txt` |

## Not verified for this release

- **ARM64 (aarch64).** CI job `build-arm64` runs on `ubuntu-24.04-arm`. Owner-reported PASS for cross-compilation and
  native runtime. No ARM64 log is held in this workspace, and no ARM64 build was run in this round.
- **Windows.** Not supported.
- **macOS.** Not tested.
- **Shared libraries** (`BUILD_SHARED_LIBS=ON`). Not part of this verification.

## Dependencies

OpenSSL, zlib, SQLite 3, libcurl, Boost (headers only), nlohmann/json and GoogleTest (tests only). Versions used: see
`BUILD_RESULTS.md`.

## Install and consumers

`cmake --install <build> --prefix <dir>` installs headers, `libcppgram.a` and CMake package files. A consumer project that
uses `find_package(CppGram CONFIG REQUIRED)` and links `cppgram::cppgram` was configured and built against an installed
copy for this release (see `BUILD_RESULTS.md`).
