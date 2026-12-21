> Historical record for earlier distributions. For 2.0.0 see [schema preparation](../../schema/README.md).

# Dependencies and pins

Verification levels:
- **Verified (registry)**: read from the vcpkg port manifest at the commit below, in this environment.
- **Verified (tag)**: read from the upstream tag, in an earlier executed session.
- **Stated**: from upstream documentation, not yet checked against the pinned archive.
- **Owner record**: a SHA-256 of the archive used. Supplied by the owner through `CPPGRAM_MBEDTLS_SHA256` / `CPPGRAM_CURL_SHA256`. None is recorded here,
  because none was obtained from an authoritative source in this environment.

vcpkg baseline commit read for this phase: `ba33ef1a2fb3c6519e819cd767bb8fd1677f1323` (microsoft/vcpkg, authored 2026-11-27). The owner must confirm it.

| Dependency | Use | Tested pin | vcpkg (registry) | Minimum enforced | Licence | Level |
|---|---|---|---|---|---|---|
| mbedTLS | all crypto primitives except scrypt | 3.6.8 | 3.6.5 (port-version 1) | 3.6.0 | Apache-2.0 (the vcpkg port says `Apache-2.0 OR GPL-2.0-or-later`; the Apache option is used) | tag (3.6.8), registry (3.6.5) |
| libsodium | scrypt only | 1.0.22 target | 1.0.22 (port-version 1) | 1.0.18 | ISC | registry |
| libcurl | HTTP transport, mbedTLS backend | 8.23.0 | 8.23.0 with feature `mbedtls`, `default-features: false` | 7.58.0 | curl licence (`curl AND ISC AND BSD-3-Clause` per port) | tag and build (earlier session) |
| Boost (asio, beast) | Bot API networking (headers only) | — | 1.92.0 (`boost-asio`, `boost-beast`) | 1.65.1 | BSL-1.0 | registry |
| nlohmann/json | JSON | — | 3.12.0 (port-version 2) | 3.7.3 | MIT | registry |
| zlib | compression | — | 1.4 | system | Zlib | registry |
| SQLite | storage (MTProto component) | — | 3.54.1 | system | blessing (public-domain-like) | registry |
| GoogleTest | tests only | — | `gtest` (feature `tests`) | system | BSD-3-Clause | registry (name only) |
| OpenSSL | none | removed | not listed; curl's default `ssl` feature would select it, so it is disabled | — | — | registry (curl port) |

## What the registry check showed

- curl's default feature `ssl` selects OpenSSL on non-Windows and schannel on Windows. The manifest sets `default-features: false`
  and `features: ["mbedtls"]` to avoid it. The `mbedtls` feature depends on the `mbedtls` port, so mbedTLS is pulled in.
- The curl port's `http3` feature requires OpenSSL. It is not requested.
- vcpkg's mbedTLS is 3.6.5. Our tested tree used 3.6.8. The manifest allows 3.6.x or later from 3.6.0. The owner must record which
  version a build used.
- vcpkg's libsodium is 1.0.22, which replaces the 1.0.20 target written earlier.

## Build order for the non-vcpkg path (Linux)

Run `tools/deps/build_mbedtls_curl.sh <prefix>` with `MBEDTLS_SHA256` and `CURL_SHA256` set. It builds mbedTLS and curl into one prefix and
records the result in `<prefix>/cppgram-deps.txt`. Then:

```
export CMAKE_PREFIX_PATH=<prefix>
export PKG_CONFIG_PATH=<libsodium-prefix>/lib/pkgconfig   # only if libsodium is not in a system path
cmake -S . -B build -G Ninja -DENABLE_TESTS=ON
```

The script checks SHA-256 before extracting anything. It refuses to run without both hashes. The download URL patterns
(GitHub release tarball for mbedTLS, curl.se for curl) are PENDING verification (VALIDATION_PENDING.md, V-DEPS-1).

## Licence notices required by a shipped binary

- mbedTLS (Apache-2.0): NOTICE (updated) and the licence text in LICENSES when a binary is shipped.
- libsodium (ISC): NOTICE (updated). The ISC text goes into LICENSES when a binary is shipped.
- libcurl (curl licence): the text goes into LICENSES when a binary is shipped.
- Boost (BSL-1.0): the text is needed only where Boost headers are distributed in a binary package.

## vcpkg baseline and version differences (implementation phase)

- Baseline in `vcpkg.json`: `ba33ef1a2fb3c6519e819cd767bb8fd1677f1323` (40 characters).
  Source: https://github.com/microsoft/vcpkg/commit/ba33ef1a2fb3c6519e819cd767bb8fd1677f1323
  The commit was read from the registry in this environment. **Owner verification is pending.** Do not treat it as
  approved until the owner confirms the hash on GitHub.
- mbedTLS: vcpkg baseline 3.6.5; script default 3.6.8. The two are different. The script is the source of truth for
  the Docker and CI builds; the vcpkg build uses 3.6.5. Neither is tested.
- libsodium: vcpkg baseline 1.0.22; minimum enforced by the manifest is 1.0.18. Not tested.
- libcurl: built on mbedTLS with OpenSSL off in both paths. The script pins 8.23.0.
- Nothing in this section claims that these versions have been built or tested.

## vcpkg baseline approval (owner, implementation purposes)

The owner approved `ba33ef1a2fb3c6519e819cd767bb8fd1677f1323` for implementation purposes, subject to full hash and
dependency validation. The owner reports that the commit is accessible in microsoft/vcpkg. Full hash and dependency
validation remain pending, and the baseline is not treated as tested.
