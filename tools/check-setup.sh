#!/usr/bin/env bash
# CI-only. Exercise the standalone installer, with no SDK prefix hints.
set -euo pipefail
cd "$(dirname "$0")/.."
src=$PWD
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cp setup.sh "$work"
cd "$work"
unset CMAKE_PREFIX_PATH CppGram_DIR cppgram_DIR CPPGRAM_HOME
export HOME="$work/user"
mkdir "$HOME"
bash setup.sh --deps
cmake -S "$src/tests/consumer" -B full
cmake --build full
./full/consumer
cmake -S "$src/examples/installed" -B bot -DWITH_FULL=ON
cmake --build bot
./bot/hello
bash setup.sh --unregister
test ! -e "$HOME/.cmake/packages/CppGram/cppgram-sdk"
test ! -e "$HOME/.cmake/packages/cppgram/cppgram-sdk"
