#!/usr/bin/env bash
# Linux. All traffic stays on loopback. No Telegram account is needed.
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
flags=(-std=c++20 -O1 -pthread -Iinclude -Wall -Wextra)
case "${1:-}" in
  "") ;;
  --sanitize)
    flags+=(-g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie -no-pie)
    export ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1
    ;;
  *) echo "usage: bash tools/check_stability.sh [--sanitize]" >&2; exit 2 ;;
esac
compiler=${CXX:-g++}
"$compiler" "${flags[@]}" -c src/botapi105/transport_curl.cpp -o "$work/transport.o"
for program in http_loopback stability; do
    "$compiler" "${flags[@]}" "bench/$program.cpp" "$work/transport.o" -lcurl -o "$work/$program"
done
python3 bench/http_loopback.py "$work/http_loopback"
python3 bench/http_loopback.py "$work/stability" --stress
