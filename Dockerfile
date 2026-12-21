# syntax=docker/dockerfile:1
#
# CppGram production image, multi-stage. Pick the library variant with --build-arg VARIANT=full|botapi105|mtproto.
#
#   full       the full library cppgram (Bot API 10.5 + MTProto). Default.
#   botapi105  cppgram_botapi105 and cppgram_core only. The MTProto schema and engine are not compiled.
#   mtproto    cppgram_mtproto and cppgram_core only. libcurl is not used.
#
# Build (NOT executed in the implementation phase; see docs/distribution/DOCKER.md):
#   docker build --build-arg VARIANT=botapi105 \
#     --build-arg MBEDTLS_SHA256=<sha256> --build-arg CURL_SHA256=<sha256> -t cppgram:botapi .
#
# The build fails closed when MBEDTLS_SHA256 or CURL_SHA256 is empty. No checksum is set here on purpose.
# Pin the base image by digest for reproducible builds: --build-arg BASE_IMAGE=ubuntu:24.04@sha256:<owner-supplied>

ARG BASE_IMAGE=ubuntu:24.04
ARG VARIANT=full
ARG MBEDTLS_VERSION=3.6.8
ARG CURL_VERSION=8.23.0
ARG MBEDTLS_SHA256
ARG CURL_SHA256

# ---------------------------------------------------------------- toolchain and build-only dependencies
FROM ${BASE_IMAGE} AS base
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update \
 && apt-get install -y --no-install-recommends \
      build-essential python3 cmake ninja-build pkg-config ca-certificates curl xz-utils bzip2 \
      libboost-dev nlohmann-json3-dev libsodium-dev zlib1g-dev libsqlite3-dev \
 && rm -rf /var/lib/apt/lists/*

# ---------------------------------------------------------------- mbedTLS and libcurl on mbedTLS (no OpenSSL)
FROM base AS deps
ARG MBEDTLS_VERSION
ARG CURL_VERSION
ARG MBEDTLS_SHA256
ARG CURL_SHA256
COPY tools/deps/build_mbedtls_curl.sh /tmp/build_mbedtls_curl.sh
RUN MBEDTLS_VERSION=${MBEDTLS_VERSION} CURL_VERSION=${CURL_VERSION} \
    MBEDTLS_SHA256=${MBEDTLS_SHA256} CURL_SHA256=${CURL_SHA256} \
    sh /tmp/build_mbedtls_curl.sh /opt/cppgram-deps \
 && rm /tmp/build_mbedtls_curl.sh

# ---------------------------------------------------------------- sources and the three variants
FROM deps AS source
WORKDIR /src
COPY . /src

FROM source AS build-full
RUN cmake -S /src -B /build -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_PREFIX_PATH=/opt/cppgram-deps -DCMAKE_INSTALL_PREFIX=/opt/cppgram \
      -DCPPGRAM_BUILD_FULL=ON -DENABLE_TESTS=OFF \
 && cmake --build /build \
 && cmake --install /build

FROM source AS build-botapi105
RUN cmake -S /src -B /build -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_PREFIX_PATH=/opt/cppgram-deps -DCMAKE_INSTALL_PREFIX=/opt/cppgram \
      -DCPPGRAM_BUILD_FULL=OFF -DCPPGRAM_BUILD_BOTAPI105=ON -DENABLE_TESTS=OFF \
 && cmake --build /build \
 && cmake --install /build

FROM source AS build-mtproto
RUN cmake -S /src -B /build -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_PREFIX_PATH=/opt/cppgram-deps -DCMAKE_INSTALL_PREFIX=/opt/cppgram \
      -DCPPGRAM_BUILD_FULL=OFF -DCPPGRAM_BUILD_MTPROTO=ON -DENABLE_TESTS=OFF \
 && cmake --build /build \
 && cmake --install /build

FROM build-${VARIANT} AS built

# ---------------------------------------------------------------- runtime: minimal, non-root, notices kept
FROM ${BASE_IMAGE} AS runtime-base
ARG VARIANT
ENV DEBIAN_FRONTEND=noninteractive
# libsodium is linked at run time for scrypt (session files). SQLite is needed only by the MTProto component.
RUN apt-get update \
 && apt-get install -y --no-install-recommends ca-certificates libstdc++6 libgcc-s1 libsodium23 zlib1g \
 && if [ "$VARIANT" != "botapi105" ]; then apt-get install -y --no-install-recommends libsqlite3-0; fi \
 && rm -rf /var/lib/apt/lists/*
# Keep the copyright notice of every runtime package that is present in the image. A missing notice fails the build.
RUN set -eu; mkdir -p /usr/share/licenses/runtime; \
    for p in libstdc++6 libgcc-s1 libsodium23 zlib1g ca-certificates; do \
      f="/usr/share/doc/$p/copyright"; \
      if [ -f "$f" ]; then cp "$f" "/usr/share/licenses/runtime/$p.copyright"; \
      else echo "missing copyright notice for $p" >&2; exit 1; fi; \
    done; \
    if [ "$VARIANT" != "botapi105" ]; then f=/usr/share/doc/libsqlite3-0/copyright; \
      [ -f "$f" ] || { echo "missing copyright notice for libsqlite3-0" >&2; exit 1; }; \
      cp "$f" /usr/share/licenses/runtime/libsqlite3-0.copyright; fi

FROM runtime-base AS runtime
ARG VARIANT
ARG BASE_IMAGE
COPY --from=built /opt/cppgram /opt/cppgram
# Third-party licence texts that the dependency build wrote (mbedTLS, curl). Notices of the library itself are in
# /opt/cppgram/share/licenses/cppgram (installed by CMake from LICENSE, NOTICE and LICENSES/).
COPY --from=built /opt/cppgram-deps/share/licenses /usr/share/licenses/third-party
ENV LD_LIBRARY_PATH=/opt/cppgram/lib \
    CPPGRAM_VARIANT=${VARIANT} \
    SSL_CERT_FILE=/etc/ssl/certs/ca-certificates.crt
RUN groupadd --system --gid 10001 cppgram \
 && useradd --system --uid 10001 --gid cppgram --no-create-home --shell /usr/sbin/nologin cppgram \
 && mkdir -p /app && chown 10001:10001 /app
WORKDIR /app
USER 10001:10001
LABEL org.opencontainers.image.title="cppgram" \
      org.opencontainers.image.description="CppGram library image (variant: ${VARIANT})" \
      org.opencontainers.image.source="https://github.com/Badmunda05/cppgram"
# No CMD: this is a library image. Build your application FROM it and copy your binary to /app.
