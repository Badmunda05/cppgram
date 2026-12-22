FROM debian:trixie-slim AS builder
RUN apt-get update && apt-get install -y --no-install-recommends build-essential cmake ninja-build libcurl4-openssl-dev nlohmann-json3-dev
WORKDIR /src
COPY CMakeLists.txt VERSION LICENSE NOTICE ./
COPY LICENSES/ LICENSES/
COPY include/ include/
COPY cmake/ cmake/
COPY src/botapi105/ src/botapi105/
COPY tools/tl_codegen/ tools/tl_codegen/
RUN cmake -S . -B /build -G Ninja -DCMAKE_BUILD_TYPE=MinSizeRel -DCPPGRAM_BUILD_FULL=OFF -DCPPGRAM_BUILD_BOTAPI105=ON && cmake --build /build --parallel 1 && cmake --install /build
COPY third_party/cpp-httplib/ third_party/cpp-httplib/
COPY examples/render/ examples/render/
RUN cmake -S examples/render -B /bot -G Ninja -DCMAKE_BUILD_TYPE=MinSizeRel && cmake --build /bot --parallel 1

FROM debian:trixie-slim
RUN apt-get update && apt-get install -y --no-install-recommends ca-certificates libcurl4t64 libstdc++6 && rm -rf /var/lib/apt/lists/*
WORKDIR /app
COPY --from=builder /bot/webbot ./
COPY examples/render/start.sh LICENSE NOTICE ./
COPY LICENSES/ LICENSES/
ENV MALLOC_ARENA_MAX=2
USER 10001:10001
EXPOSE 10000
ENTRYPOINT ["/bin/sh", "/app/start.sh", "/app/webbot"]
