#!/usr/bin/env bash
# Run from a private terminal. Nothing is written to the project except build files.
set +x
set -euo pipefail
umask 077
mode=${1:-}
case "$#:$mode" in
    0:|1:--offline) ;;
    2:--scan)
        [[ "$2" =~ ^[1-5]$ ]] || { echo "Choose 1 to 5 documents." >&2; exit 2; }
        count="$2"
        ;;
    2:--file)
        fixture=$(realpath -e -- "$2")
        [[ -f "$fixture" && -r "$fixture" && -s "$fixture" && $(stat -c %s -- "$fixture") -le 67108864 ]] ||
            { echo "Choose a readable document of 1 byte to 64 MiB." >&2; exit 2; }
        ;;
    *) echo "usage: bash tools/validate_live.sh [--offline | --file PATH | --scan COUNT]" >&2; exit 2 ;;
esac
cd "$(dirname "$0")/.."
root="$PWD"
build="${BUILD_DIR:-build/phase9}"
cmake -S . -B "$build" -DCMAKE_BUILD_TYPE=MinSizeRel -DCPPGRAM_BUILD_FULL=ON -DBUILD_LIVE_TESTS=ON
cmake --build "$build" --target cppgram_live_tests --parallel "${JOBS:-2}"
bin="$(realpath "$build/cppgram_live_tests")"
bash tools/check_live_tests_offline.sh "$bin"
if [[ "${1:-}" == --offline ]]; then exit 0; fi

command -v timeout >/dev/null
work=$(mktemp -d)
trap 'cd "$root"; rm -rf -- "$work"' EXIT
cd "$work"
export TG_LIVE_DIR="$PWD" TG_DEBUG=0 TG_DC=2
read -rsp 'API ID: ' TG_API_ID
echo
read -rsp 'API hash: ' TG_API_HASH
echo
read -rsp 'Bot token: ' TG_BOT_TOKEN
echo
if [[ ! "$TG_API_ID" =~ ^[1-9][0-9]*$ || ! "$TG_API_HASH" =~ ^[[:xdigit:]]{32}$ || ! "$TG_BOT_TOKEN" =~ ^[0-9]+:[A-Za-z0-9_-]+$ ]]; then
    echo "Invalid credential format. Check your local inputs." >&2
    exit 2
fi
CPPGRAM_SESSION_PASSPHRASE=$(python3 -c 'import secrets;print(secrets.token_hex(32))')
export CPPGRAM_SESSION_PASSPHRASE TG_API_ID TG_API_HASH TG_BOT_TOKEN
unset CPPGRAM_PRIVATE_CODE CPPGRAM_LOCAL_DOCUMENT CPPGRAM_ROUTE_SCAN
if [[ "$mode" == --scan ]]; then
    CPPGRAM_PRIVATE_CODE=$(python3 -c 'import secrets,sys;print(secrets.token_hex(12*int(sys.argv[1])))' "$count")
    export CPPGRAM_ROUTE_SCAN=1 CPPGRAM_PRIVATE_CODE
    echo "Use non-sensitive documents. Two reads per file. Messages stay in Telegram."
    timeout -k 5s "$((300 * count))s" "$bin" file_routes
    exit 0
fi
if [[ "$mode" == --file ]]; then
    export CPPGRAM_LOCAL_DOCUMENT="$fixture"
    CPPGRAM_PRIVATE_CODE=$(python3 -c 'import secrets;print(secrets.token_hex(12))')
    export CPPGRAM_PRIVATE_CODE
    echo "Your Telegram document and reply stay in chat. Only local temporary files are removed."
    timeout -k 5s 300s "$bin" file_routes
    exit 0
fi
for test in session_restore reconnect; do
    echo "Checking $test"
    timeout -k 5s 180s "$bin" "$test"
done
echo "Private chat test: the bot sends a text and a 4 KiB file, edits the text and removes both."
echo "Your command stays in chat. If interrupted, inspect the chat for leftovers."
CPPGRAM_PRIVATE_CODE=$(python3 -c 'import secrets;print(secrets.token_hex(12))')
export CPPGRAM_PRIVATE_CODE
timeout -k 5s 300s "$bin" private_roundtrip
echo "LIVE VALIDATION PASS"
