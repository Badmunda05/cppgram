#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../../.."
ntg=${NTG_DIR:-"$HOME/ShizuMusic-master/vendor/ntgcalls"}
build=${BUILD_DIR:-build/phase9}
if [[ ! -f "$ntg/include/ntgcalls.h" || ! -f "$ntg/lib/libntgcalls.so" ]]; then
    echo 'Set NTG_DIR to the extracted NTgCalls 2.1.0 directory containing include/ and lib/.' >&2
    exit 1
fi
cmake -S . -B "$build" -DCMAKE_BUILD_TYPE=MinSizeRel -DCPPGRAM_BUILD_FULL=ON \
    -DCPPGRAM_NTGCALLS_EXAMPLE=ON -DNTG_DIR="$(realpath "$ntg")"
cmake --build "$build" --parallel "${JOBS:-1}" --target cppgram_ntgcalls_adapter_test cppgram_ntgcalls
bin="$build/examples/live_tests/ntgcalls"
"$bin/cppgram_ntgcalls_adapter_test"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
# Two seconds of stereo silence. No account or remote media required.
dd if=/dev/zero of="$tmp/check.pcm" bs=384000 count=2 status=none
"$bin/cppgram_ntgcalls" --check "$tmp/check.pcm"
