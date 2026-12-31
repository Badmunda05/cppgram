#!/usr/bin/env bash
# Linux / WSL. No network call to Telegram unless --probe or --live is explicitly selected.
set +x
set -euo pipefail
umask 077
cd "$(dirname "$0")/../../.."
case "${1:---offline}" in
    --offline|--probe|--live) ;;
    *) echo "Usage: bash examples/live_tests/ntgcalls/voice.sh [--offline | --probe | --live]" >&2; exit 2 ;;
esac
dir=examples/live_tests/ntgcalls
bin="${BUILD_DIR:-build/phase9}/$dir/cppgram_ntgcalls"
bash "$dir/check.sh"
if [[ ${1:-} != --probe ]]; then
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
python3 - "$work" <<'PY'
import math, pathlib, struct, sys
# Six four-second stereo test signals, each with a different number of short pulses.
rate = 96000
pulse = bytearray()
for i in range(rate // 5):
    envelope = min(1, i / 960, (rate // 5 - 1 - i) / 960)
    sample = round(4800 * envelope * math.sin(2 * math.pi * 800 * i / rate))
    pulse.extend(struct.pack("<hh", sample, sample))
for n in range(1, 7):
    audio = bytearray(4 * rate * 4)
    for i in range(n):
        start = (rate + i * (rate * 2 // 5)) * 4
        audio[start:start + len(pulse)] = pulse
    (pathlib.Path(sys.argv[1]) / f"{n}.pcm").write_bytes(audio)
PY
if [[ ${1:-} != --live ]]; then
    for file in "$work"/*.pcm; do "$bin" --check "$file"; done
    echo "Six individual inputs prepared offline. Live switching and audibility untested."
    exit 0
fi
echo "Use your own active test call with permission. The assistant will transmit six groups of beeps unmuted."
else
    echo "Probe only. No call will be joined."
fi
read -rp 'Test group username: ' group
group=${group#@}
[[ "$group" =~ ^[A-Za-z][A-Za-z0-9_]{3,31}$ ]] || { echo "Invalid username." >&2; exit 2; }
read -rp 'Existing signed-in CppGram user session (absolute Linux path): ' TG_SESSION
[[ "$TG_SESSION" == /* && -f "$TG_SESSION" && -s "$TG_SESSION" && ! -L "$TG_SESSION" ]] ||
    { echo "Use an existing owner-only user session file." >&2; exit 2; }
read -rsp 'API ID: ' TG_API_ID
echo
read -rsp 'API hash: ' TG_API_HASH
echo
[[ "$TG_API_ID" =~ ^[1-9][0-9]*$ && "$TG_API_HASH" =~ ^[[:xdigit:]]{32}$ ]] ||
    { echo "Invalid API credentials format." >&2; exit 2; }
read -rsp 'Existing session passphrase (Enter if not used): ' CPPGRAM_SESSION_PASSPHRASE
echo
if [[ -n "$CPPGRAM_SESSION_PASSPHRASE" ]]; then
    export CPPGRAM_SESSION_PASSPHRASE
else
    unset CPPGRAM_SESSION_PASSPHRASE
fi
export TG_API_ID TG_API_HASH TG_SESSION
status=0
if [[ "$1" == --probe ]]; then
    timeout -k 15s 90s "$bin" --probe "$group" || status=$?
else
    timeout -k 15s 240s "$bin" --six "$group" "$work" || status=$?
fi
unset TG_API_ID TG_API_HASH TG_SESSION CPPGRAM_SESSION_PASSPHRASE
if [[ "$1" == --probe ]]; then exit "$status"; fi
if (( status )); then
    echo "Voice test incomplete. Check that the assistant left the call." >&2
    exit "$status"
fi
read -rp 'Did a second participant hear all six groups (1 to 6 beeps)? [yes/no/skip] ' heard
case "$heard" in
    yes) echo "RESULT voice_listener: PASS - confirmed by listener" ;;
    no) echo "RESULT voice_listener: FAIL - missing audio"; exit 1 ;;
    *) echo "RESULT voice_listener: SKIP - no confirmation"; exit 3 ;;
esac
