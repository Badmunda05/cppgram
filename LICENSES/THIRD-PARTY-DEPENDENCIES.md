# Third-party dependencies and licences

This file names the licence of each dependency. It does **not** contain the licence texts. Copy each text from the verified
upstream archive (see `docs/distribution/CHECKSUMS.md`) into the release. The Docker build copies the texts that the
dependency script writes to `share/licenses/` in the dependency prefix.

| Dependency | Used by | Licence chosen | Notes |
|---|---|---|---|
| mbedTLS 3.6.x | MTProto crypto backend, libcurl TLS | Apache-2.0 | mbedTLS is dual-licensed Apache-2.0 or GPL-2.0-or-later. The Apache-2.0 option is the one used. Confirm in the archive's LICENSE. |
| libcurl (built on mbedTLS, OpenSSL off) | Bot API HTTP transport | curl licence (MIT/X-style) | Confirm in COPYING. |
| libsodium 1.0.18+ (target 1.0.22) | scrypt only | ISC | Confirm in LICENSE. |
| Boost (asio, beast, headers) | Bot API networking | BSL-1.0 | Header-only use. |
| nlohmann/json | JSON in both components | MIT | |
| RFC 7914 test vectors (data) | scrypt tests | IETF Trust, Copyright (c) 2016 (Percival, Josefsson) | Data only. Code extracted from the RFC must add the Simplified BSD text. |
| SQLite 3 | MTProto session storage | Public domain | No notice is required, but include the statement if the owner prefers. |
| zlib | Compression | zlib licence | |
| GoogleTest | Tests only, not shipped | BSD-3-Clause | Not in binary archives. |
| wiz0u/WTelegramClient (3 declarations only) | schema/mtproto_legacy_auth.tl | MIT | Not a build dependency: the source of three legacy MTProto auth declarations (p_q_inner_data, p_q_inner_data_temp, server_DH_params_fail), replacing their prior TDLib sourcing. See `LICENSES/WTelegramClient-NOTICE.txt`. |
| libidn2, nghttp2, libpsl, brotli, zstd, libssh, libgsasl, GSSAPI | libcurl optional libraries, **all disabled** | Not linked | `build_mbedtls_curl.sh` switches each off, so none enters binaries it builds. A libcurl built elsewhere brings the licences of whatever it links (libidn2 is LGPL-3.0-or-later or GPL-2.0-or-later); ship those texts with such binaries. |

Versions are the ones pinned in `vcpkg.json` and `tools/deps/build_mbedtls_curl.sh`. The WSL release candidate 7e112cb was validated using mbedTLS 3.6.8, libcurl 8.23.0 and libsodium 1.0.18. See dependencies/BUILD-DEPENDENCIES.txt for the build inventory.


## Release preparation

The dependencies directory contains original license files and
Ubuntu package copyright documents collected from the validated
build environment. These documents are retained without editing.
`BUILD-DEPENDENCIES.txt` is the record of that environment: it lists
libidn2, nghttp2, libpsl, brotli and zstd development packages because the
environment had them installed. Their notice files were moved to
docs/historical/ when those libraries were disabled in the curl build.

The collected notices do not by themselves establish complete
license compliance or satisfy all corresponding-source obligations.

See schema/README.md for external Layer 233 build inputs and scope.
