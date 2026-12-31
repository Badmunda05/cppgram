#!/usr/bin/env bash
# Private release rehearsal. Does not tag, publish, install or contact Telegram.
set -euo pipefail
cd "$(dirname "$0")/.."
git diff --quiet HEAD -- || { echo "Commit tracked changes before the rehearsal" >&2; exit 1; }
version=$(cat VERSION)
export SOURCE_DATE_EPOCH=$(git log -1 --format=%ct)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
out="$PWD/dist/rehearsal/$(git rev-parse HEAD)"
zip="cppgram-$version-source.zip"
bash tools/check_version.sh
make package verify-release RELEASE_ZIP="$work/$zip"
make package RELEASE_ZIP="$work/repeat.zip"
cmp "$work/$zip" "$work/repeat.zip"
echo "Source ZIP reproduced byte for byte"
unzip -q "$work/$zip" -d "$work"
cd "$work/cppgram-$version"
bash tools/check_version.sh
cmake -S . -B host -G Ninja -DCPPGRAM_GENERATOR_ONLY=ON
cmake --build host --target tl-check
python3 tools/check_cmake_sources.py
bash tests/tl_codegen/run_regression.sh "$PWD/host/cppgram_tl_codegen" tests/tl_codegen "$PWD/host/regression"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=MinSizeRel \
    -DCPPGRAM_BUILD_FULL=ON -DCPPGRAM_BUILD_MTPROTO=ON -DCPPGRAM_BUILD_BOTAPI105=ON \
    -DCPPGRAM_BUILD_BOTAPI105_WEBHOOK=ON -DCPPGRAM_WEBHOOK_POSIX=ON \
    -DBUILD_SHARED_LIBS=OFF -DENABLE_TESTS=ON
cmake --build build --parallel "${JOBS:-1}"
bash -n examples/live_tests/ntgcalls/voice.sh
ctest --test-dir build --output-on-failure --no-tests=error --timeout 600
sha256sum -c --quiet schema/SHA256SUMS.txt
bash tools/cppinstall build
deb="cppgram-dev_${version}-2_$(dpkg --print-architecture).deb"
bash tools/verify_sdk_deb.sh "$deb"
mkdir -p "$out"
cp "$work/$zip" "$deb" "$out/"
cd "$out"
sha256sum "$zip" > "$zip.sha256"
sha256sum "$deb" > "$deb.sha256"
sha256sum -c "$zip.sha256" "$deb.sha256"
cat "$zip.sha256" "$deb.sha256"
echo "Private rehearsal complete in $out"
