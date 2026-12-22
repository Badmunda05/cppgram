#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
base=$PWD
export VCPKG_ROOT="${VCPKG_ROOT:-$HOME/vcpkg}"
export VCPKG_MAX_CONCURRENCY=1 CMAKE_BUILD_PARALLEL_LEVEL=1
triplet=x64-linux-cppgram
cd examples/installed
"$VCPKG_ROOT/vcpkg" install --triplet="$triplet"
prefix="$PWD/vcpkg_installed/$triplet"
test -f "$prefix/lib/libcppgram.a"
test -f "$prefix/lib/libcppgram_botapi105.a"
out="$base/build-vcpkg-check"
cmake -S . -B "$out" -G Ninja -DCMAKE_BUILD_TYPE=Release -DWITH_FULL=ON \
    -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" \
    -DVCPKG_TARGET_TRIPLET="$triplet" -DVCPKG_INSTALLED_DIR="$PWD/vcpkg_installed" \
    -DVCPKG_MANIFEST_INSTALL=OFF -Dcppgram_DIR="$prefix/share/cppgram"
cmake --build "$out" --parallel 1
"$out/hello"
