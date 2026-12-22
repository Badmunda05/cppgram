#!/usr/bin/env bash
set -euo pipefail
binary=${1:?pass the path of the Debian 13 amd64 webbot executable}
out=${2:-dist/render}
root=$(cd "$(dirname "$0")/.." && pwd)
test -x "$binary"
mkdir -p "$(dirname "$out")"
mkdir "$out"
cp "$binary" "$out/webbot"
cp -R "$root"/{LICENSE,NOTICE,LICENSES} "$root/examples/render/start.sh" "$out/"
sed 's|./examples/render/Dockerfile|./Dockerfile|' "$root/examples/render/render.yaml" > "$out/render.yaml"
cd "$out"
sha256sum webbot > SHA256SUMS
cat > Dockerfile <<'DOCKER'
FROM debian:trixie-slim
RUN apt-get update && apt-get install -y --no-install-recommends ca-certificates libcurl4t64 libstdc++6 && rm -rf /var/lib/apt/lists/*
WORKDIR /app
COPY start.sh ./
COPY webbot SHA256SUMS LICENSE NOTICE ./
COPY LICENSES/ LICENSES/
RUN sha256sum -c SHA256SUMS && chmod 755 webbot && ldd ./webbot > /tmp/deps && ! grep -q "not found" /tmp/deps
ENV MALLOC_ARENA_MAX=2
USER 10001:10001
EXPOSE 10000
ENTRYPOINT ["/bin/sh", "/app/start.sh", "/app/webbot"]
DOCKER
