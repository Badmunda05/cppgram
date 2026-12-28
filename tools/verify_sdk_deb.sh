#!/usr/bin/env bash
# Check a trusted local combined SDK without installing anything system-wide.
set -euo pipefail
deb=$(realpath -e -- "${1:?pass the local cppgram-dev .deb path}")
root=$(cd "$(dirname "$0")/.." && pwd)
version=$(cat "$root/VERSION")
[[ $(dpkg-deb -f "$deb" Package) == cppgram-dev ]]
[[ $(dpkg-deb -f "$deb" Version) == "$version"-* ]]
[[ $(dpkg-deb -f "$deb" Architecture) == "$(dpkg --print-architecture)" ]]
dpkg-deb -f "$deb" Package Version Architecture Depends
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
dpkg-deb -x "$deb" "$work/package"
prefix="$work/package/usr"
for file in LICENSE NOTICE LICENSES/CPPGRAM-MIT.txt LICENSES/WTelegramClient-NOTICE.txt LICENSES/cpp-httplib-MIT.txt; do
    cmp "$root/$file" "$prefix/share/licenses/cppgram/$file"
done
cfg=$(find "$prefix" -name CppGramConfig.cmake -print -quit)
[[ -n "$cfg" ]] || { echo "Missing CppGramConfig.cmake" >&2; exit 1; }
dir=$(dirname "$cfg")
cd "$work"
# Pin each package spelling to the unpacked SDK. Reject a fallback to an installed copy.
for name in CppGram cppgram; do
    if [[ "$name" == CppGram ]]; then
        example=tests/consumer
        target=consumer
        extra=()
    else
        example=examples/installed
        target=hello
        extra=(-DWITH_FULL=ON)
    fi
    cmake -S "$root/$example" -B "$target-build" -G Ninja -DCMAKE_BUILD_TYPE=MinSizeRel \
        "-D${name}_DIR=$dir" -DCMAKE_FIND_USE_PACKAGE_REGISTRY=OFF "${extra[@]}"
    grep -Fxq "${name}_DIR:PATH=$dir" "$target-build/CMakeCache.txt" ||
        grep -Fxq "${name}_DIR:UNINITIALIZED=$dir" "$target-build/CMakeCache.txt"
    cmake --build "$target-build" --parallel 1
    "./$target-build/$target"
done
echo "Combined SDK PASS: both CMake consumers ran from the extracted package"
