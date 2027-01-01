#!/usr/bin/env bash
# CI producer. The end user runs install.sh instead.
set -euo pipefail
cd "$(dirname "$0")/.."
out=$(realpath -m "${1:?output directory}")
mkdir -p "$out"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
sdk="$work/sdk"
arch=$(uname -m)
case $arch in
  x86_64) arch=x64 ;;
  aarch64|arm64) arch=arm64 ;;
  *) exit 2 ;;
esac
if [[ ${PREFIX:-} == */com.termux/* ]]; then
  platform=termux-$arch
else
  platform=linux-$arch
  # Provide the same static TLS dependency to consumers on Ubuntu and Debian.
  curl -fsSL --retry 3 https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-3.6.8/mbedtls-3.6.8.tar.bz2 -o "$work/tls.tbz"
  echo "bc54b818e87f49c0b3281dd85d24adaede0e63b4e822e3fbd49c005a38b9595b  $work/tls.tbz" | sha256sum -c -
  tar xjf "$work/tls.tbz" -C "$work"
  cmake -S "$work/mbedtls-3.6.8" -B "$work/tls" -G Ninja -DCMAKE_INSTALL_PREFIX="$sdk" \
    -DCMAKE_BUILD_TYPE=MinSizeRel -DENABLE_PROGRAMS=OFF -DENABLE_TESTING=OFF \
    -DUSE_SHARED_MBEDTLS_LIBRARY=OFF -DUSE_STATIC_MBEDTLS_LIBRARY=ON -DCMAKE_POSITION_INDEPENDENT_CODE=ON
  cmake --build "$work/tls" --target install -j 2
  cp "$work/mbedtls-3.6.8/LICENSE" "$sdk/MBEDTLS-LICENSE"
fi
cmake -S . -B "$work/build" -G Ninja -DCMAKE_BUILD_TYPE=MinSizeRel -DBUILD_SHARED_LIBS=OFF \
  -DCMAKE_PREFIX_PATH="$sdk" -DCMAKE_INSTALL_PREFIX="$sdk" -DCMAKE_INSTALL_LIBDIR=lib \
  -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DENABLE_TESTS=OFF -DCPPGRAM_BUILD_FULL=ON -DCPPGRAM_BUILD_BOTAPI105=ON
cmake --build "$work/build" --target install -j "${JOBS:-2}"
echo "$platform" > "$sdk/PLATFORM"
sed -n 's/^release=//p' install.sh > "$sdk/RELEASE"
file="cppgram-$platform.tar.gz"
tar czf "$out/$file" -C "$sdk" .
(cd "$out" && sha256sum "$file" > "$file.sha256")
rm -rf "$sdk"
export CPPGRAM_HOME="$work/relocated"
CPPGRAM_PACKAGE_DIR="$out" bash install.sh
for sample in tests/consumer examples/installed; do
  build="$work/${sample##*/}"
  cmake -S "$sample" -B "$build" -G Ninja -DCMAKE_PREFIX_PATH="$CPPGRAM_HOME/current" -DWITH_FULL=ON
  cmake --build "$build" -j 1
done
"$work/consumer/consumer"
"$work/installed/hello"
