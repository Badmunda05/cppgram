# Distribution

Status: configuration and documentation are prepared. NOTHING IS BUILT OR PUBLISHED. Every item below is PENDING
(VALIDATION_PENDING.md, V-PKG-*). No release is created by these files.

## 1. Compiler and ABI requirements

- C++20 (`cxx_std_20`). CMake 3.20 or newer for the library, 3.25 for `CMakePresets.json`.
- Verified only on the compilers listed in CRYPTO_VALIDATION.md: GCC (Ubuntu 24.04) and Clang 18 (pending for this tree). MSVC 2022,
  Apple Clang and AArch64 are configured but not verified (VALIDATION_PENDING.md, V-XPLAT-1).
- ABI: compile and link the library with the same compiler family and major version as the application. The public types use
  `std::string`, `std::optional`, `std::variant` and `std::shared_ptr`, so their layout depends on the standard library. Do not mix
  libstdc++ and libc++, and do not mix MSVC runtimes.
- Shared builds define `CPPGRAM_DLL` for consumers. On Windows the components define `cppgram_EXPORTS` privately.
- The package is versioned with SameMajorVersion compatibility (`CppGramConfigVersion.cmake`).
- Runtime dependencies: libsodium (dynamic or static), mbedTLS (static in the official builds), libcurl built on mbedTLS, zlib,
  SQLite (only with the MTProto component). A dynamic build of libcurl from a distribution links OpenSSL, which the no-OpenSSL goal
  does not allow (see section 3).

## 2. CMake `find_package` integration

```
find_package(CppGram 1.0 CONFIG REQUIRED COMPONENTS botapi)   # or no COMPONENTS for the full library
target_link_libraries(app PRIVATE cppgram::botapi)
```

Components are exposed as `cppgram::botapi`, `cppgram::mtproto` and `cppgram::core`. The full library is `cppgram::cppgram`.
Installation layout and the package config are described in `docs/build/MODULAR_BUILD.md`.

## 3. vcpkg

- `vcpkg.json` lists the dependencies. Verified against `microsoft/vcpkg` ports at commit ba33ef1a2fb3c6519e819cd767bb8fd1677f1323, which
  was fetched for this phase. The owner must confirm the baseline before use.
- curl uses `default-features: false` and feature `mbedtls`. The curl port's default feature `ssl` selects OpenSSL on non-Windows
  platforms, so it is disabled on purpose.
- vcpkg's mbedtls port is 3.6.5 at that baseline. The tested tree used 3.6.8. The manifest requires `>= 3.6.0`, so the vcpkg build
  is a different patch release from the one the record refers to. Record this in every release.
- libsodium: port 1.0.22 at that baseline, requirement `>= 1.0.18`.
- Boost: boost-asio and boost-beast 1.92.0 at that baseline (header-only, needs no library component).
- The `tests` feature adds GoogleTest.
- No `builtin-baseline` hash has been invented: the value above is the registry commit that was fetched. Update it with
  `vcpkg x-update-baseline` when you upgrade.

## 4. Debian and Ubuntu packages

- `debian/` is a skeleton (`control`, `rules`, `copyright`, `changelog`, `source/format`). It uses debhelper with the CMake build system.
- It is NOT buildable as-is and is not a release artifact. Three blockers:
  1. Ubuntu `libcurl4` links OpenSSL. A package built against it would depend on OpenSSL. Until a libcurl on mbedTLS is packaged, the
     no-OpenSSL claim does not hold for `.deb` files.
  2. Ubuntu 24.04 ships mbedTLS 2.28 (too old). A package needs mbedTLS 3.6 from a package or a source build.
  3. The Layer 233 blocker stays open (docs/historical/LAYER233_BLOCKER.md). A distributed binary includes the MTProto schema.
- Changelog distribution is `UNRELEASED`.

## 5. Precompiled binary archives

- `CPPGRAM_PACKAGING=ON` configures CPack for TGZ and ZIP archives. Run `cpack` after a Release build, from the build directory.
- `.github/workflows/binary-release.yml` builds Linux, macOS and Windows archives. It is **manual only** (`workflow_dispatch`). It uploads
  workflow artifacts. It creates no GitHub release and no tag. Publishing is a separate, owner-approved step.
- The workflow needs the repository variables `CPPGRAM_MBEDTLS_SHA256` and `CPPGRAM_CURL_SHA256` (Linux job) and a vcpkg installation (Windows and
  macOS jobs).

## 6. Heroku-compatible installation

- Heroku does not ship a C++ library. An application that uses CppGram is built on Heroku with CMake, and then it needs these packages.
- `Aptfile` lists the apt packages for the `heroku-apt-buildpack`. It does NOT provide mbedTLS 3.6 or libcurl on mbedTLS.
- For those, run `tools/deps/build_mbedtls_curl.sh` from a `bin/compile` script of your application, with the SHA-256 values
  supplied as config vars (`heroku config:set CPPGRAM_MBEDTLS_SHA256=...`). Set `CMAKE_PREFIX_PATH` to the prefix it writes.
- Not verified on Heroku (PENDING).

## 7. Release checklist for a future release (not done)

1. Owner records SHA-256 values for mbedTLS, libcurl and libsodium in DEPENDENCIES.md.
2. All PENDING items in VALIDATION_PENDING.md that apply to the release are PASSED and recorded.
3. Licence notices for every linked binary are in LICENSES (ISC for libsodium, Apache-2.0 for mbedTLS, curl licence for libcurl, BSL for Boost headers).
4. The Layer 233 schema is verified for redistribution, or the release states the blocker.
5. Only then: tag, release, and publish. None of these steps is done here.

## Docker, Heroku, notices and checksums (implementation phase)

- Docker: `Dockerfile` and `.dockerignore` are present. Variants `full`, `botapi`, `mtproto`. The image is not built or
  tested. See `docs/distribution/DOCKER.md`.
- Checksums: owner steps and fail-closed behaviour are in `docs/distribution/CHECKSUMS.md`. No hash is set in the repo.
- Licence notices in binary archives: `LICENSE`, `NOTICE`, and `LICENSES/THIRD-PARTY-DEPENDENCIES.md` must be shipped. The
  dependency licence texts come from verified upstream archives. Clearance is not complete; see
  `docs/independence/CURRENT_LICENSE_SCOPE.md`.
- vcpkg overlay port: `ports/cppgram/` builds the local tree. Not tested.
- Heroku: `Aptfile` lists the build packages. Tested only in the owner's environment, not here.
