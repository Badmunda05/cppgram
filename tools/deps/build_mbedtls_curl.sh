#!/usr/bin/env bash
# Builds mbedTLS and libcurl (mbedTLS backend, OpenSSL disabled) from pinned source archives into one prefix, so that CMake
# can find them through CMAKE_PREFIX_PATH. Used by CI and by the Linux install guide.
#
# Usage:  tools/deps/build_mbedtls_curl.sh <prefix>
# Required environment (no defaults for hashes, on purpose):
#   MBEDTLS_SHA256   SHA-256 of mbedtls-${MBEDTLS_VERSION}.tar.bz2, copied from the owner's record (DEPENDENCIES.md)
#   CURL_SHA256      SHA-256 of curl-${CURL_VERSION}.tar.xz, copied from the owner's record
# Optional: MBEDTLS_VERSION (default 3.6.8), CURL_VERSION (default 8.23.0), JOBS (default: nproc)
#
# Not executed in the implementation phase. Run it on WSL or in CI. The download URL patterns below must be checked on the
# first real run (see VALIDATION_PENDING.md, V-DEPS-1); a wrong URL fails the hash check, it does not install anything.
set -euo pipefail

PREFIX="${1:?usage: $0 <prefix>}"
MBEDTLS_VERSION="${MBEDTLS_VERSION:-3.6.8}"
CURL_VERSION="${CURL_VERSION:-8.23.0}"
JOBS="${JOBS:-$(nproc 2>/dev/null || echo 2)}"
: "${MBEDTLS_SHA256:?set MBEDTLS_SHA256 (see docs/independence/DEPENDENCIES.md)}"
: "${CURL_SHA256:?set CURL_SHA256 (see docs/independence/DEPENDENCIES.md)}"

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
mkdir -p "$PREFIX"
PREFIX="$(cd "$PREFIX" && pwd)"

fetch() { # url sha256 destination
    curl --proto '=https' --tlsv1.2 -fsSL --retry 3 -o "$3" "$1"
    echo "$2  $3" | sha256sum -c --quiet || { echo "checksum mismatch for $1" >&2; exit 1; }
}

# mbedTLS: release archive, built static, no programs or tests.
MBEDTLS_URL="https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-${MBEDTLS_VERSION}/mbedtls-${MBEDTLS_VERSION}.tar.bz2"
fetch "$MBEDTLS_URL" "$MBEDTLS_SHA256" "$WORK/mbedtls.tar.bz2"
tar -xjf "$WORK/mbedtls.tar.bz2" -C "$WORK"
cmake -S "$WORK/mbedtls-${MBEDTLS_VERSION}" -B "$WORK/mbedtls-build" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$PREFIX" \
    -DBUILD_SHARED_LIBS=OFF \
    -DENABLE_TESTING=OFF \
    -DENABLE_PROGRAMS=OFF
cmake --build "$WORK/mbedtls-build" --parallel "$JOBS"
cmake --install "$WORK/mbedtls-build"
# Keep the licence text that ships with the archive (Apache-2.0 option is used; see DEPENDENCIES.md).
license_copy() { # source-file destination-name
    [ -f "$1" ] || { echo "licence file missing in archive: $1" >&2; exit 1; }
    install -D -m 0644 "$1" "$PREFIX/share/licenses/$2/$(basename "$1")"
}
license_copy "$WORK/mbedtls-${MBEDTLS_VERSION}/LICENSE" mbedtls

# libcurl: mbedTLS only. OpenSSL is disabled explicitly so that CMake cannot pick it up from the system.
# Optional curl libraries are switched off explicitly. curl links each of them whenever its development package happens
# to be installed, so the set of licences a build needs would depend on the build machine. CppGram never asks for
# compressed responses, cookies or a specific HTTP version, so none of them is used:
#   libidn2 (LGPL-3.0-or-later)   non-ASCII host names are not converted to punycode; pass the ASCII (xn--) form
#   nghttp2                       HTTP/2 is not negotiated; requests use HTTP/1.1
#   libpsl, brotli, zstd          cookie public-suffix checks and brotli/zstd response decoding are unavailable
#   libssh, libgsasl, GSSAPI      not used (off by default; pinned so that a later default change cannot enable them)
CURL_URL="https://curl.se/download/curl-${CURL_VERSION}.tar.xz"
fetch "$CURL_URL" "$CURL_SHA256" "$WORK/curl.tar.xz"
tar -xJf "$WORK/curl.tar.xz" -C "$WORK"
cmake -S "$WORK/curl-${CURL_VERSION}" -B "$WORK/curl-build" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$PREFIX" \
    -DCMAKE_PREFIX_PATH="$PREFIX" \
    -DCMAKE_DISABLE_FIND_PACKAGE_OpenSSL=ON \
    -DCURL_USE_LIBSSH2=OFF \
    -DCURL_DISABLE_LDAP=ON \
    -DCURL_DISABLE_LDAPS=ON \
    -DCURL_USE_OPENSSL=OFF \
    -DCURL_USE_MBEDTLS=ON \
    -DCURL_USE_GNUTLS=OFF \
    -DCURL_USE_WOLFSSL=OFF \
    -DCURL_USE_SCHANNEL=OFF \
    -DCURL_USE_SECTRANSP=OFF \
    -DCURL_ZLIB=ON \
    -DUSE_LIBIDN2=OFF \
    -DUSE_NGHTTP2=OFF \
    -DCURL_USE_LIBPSL=OFF \
    -DCURL_BROTLI=OFF \
    -DCURL_ZSTD=OFF \
    -DCURL_USE_LIBSSH=OFF \
    -DCURL_USE_GSASL=OFF \
    -DCURL_USE_GSSAPI=OFF \
    -DCURL_CA_BUNDLE="${CURL_CA_BUNDLE:-/etc/ssl/certs/ca-certificates.crt}" \
    -DBUILD_SHARED_LIBS=OFF \
    -DBUILD_CURL_EXE=OFF \
    -DBUILD_TESTING=OFF \
    -DENABLE_CURL_MANUAL=OFF
cmake --build "$WORK/curl-build" --parallel "$JOBS"
cmake --install "$WORK/curl-build"
license_copy "$WORK/curl-${CURL_VERSION}/COPYING" curl

# Records what was built. The CA bundle path is the system bundle that the ca-certificates package provides; the runtime
# image must install ca-certificates (see Dockerfile).
# Record what was built. Checked by the owner against DEPENDENCIES.md.
{
    echo "mbedtls ${MBEDTLS_VERSION} sha256=${MBEDTLS_SHA256}"
    echo "curl ${CURL_VERSION} sha256=${CURL_SHA256} ssl=mbedtls openssl=disabled optional-libs=none"
} > "$PREFIX/cppgram-deps.txt"
echo "built into $PREFIX (see $PREFIX/cppgram-deps.txt)"
