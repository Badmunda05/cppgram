#!/usr/bin/env bash
# Run only in disposable CI environments.
set -euo pipefail
cd "$(dirname "$0")/../.."
unset CMAKE_PREFIX_PATH CPPGRAM_HOME CppGram_DIR cppgram_DIR
bash apt.sh
if [[ ${PREFIX:-} == */com.termux/* ]]; then
  pkg install -y cppgram
else
  sudo apt install -y cppgram
fi
dpkg-query -W cppgram
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cmake -S tests/consumer -B "$work/full"
cmake --build "$work/full"
"$work/full/consumer"
cmake -S examples/installed -B "$work/bot" -DWITH_FULL=ON
cmake --build "$work/bot"
"$work/bot/hello"
bash apt.sh --remove
