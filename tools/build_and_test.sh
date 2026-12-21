#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
build="${BUILD_DIR:-build/phase9}"
cmake -S . -B "$build" -DCMAKE_BUILD_TYPE=Release \
    -DCPPGRAM_BUILD_FULL=ON -DCPPGRAM_BUILD_MTPROTO=ON \
    -DCPPGRAM_BUILD_BOTAPI105=ON -DCPPGRAM_BUILD_BOTAPI105_WEBHOOK=ON \
    -DCPPGRAM_WEBHOOK_POSIX=ON -DENABLE_TESTS=ON "$@"
cmake --build "$build" --parallel "${JOBS:-2}"
(cd "$build" && ctest --output-on-failure)
sha256sum -c --quiet schema/SHA256SUMS.txt
