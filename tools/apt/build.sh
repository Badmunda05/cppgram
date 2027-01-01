#!/usr/bin/env bash
# Produce a versioned, signed APT snapshot from the published SDKs.
set -euo pipefail
out=$(realpath -m "${1:?new output directory}")
mkdir "$out"
work=$(mktemp -d)
export GNUPGHOME="$work/gnupg"
mkdir -m700 "$GNUPGHOME"
trap 'gpgconf --kill gpg-agent || true; rm -rf -- "$work"' EXIT
version=2.0.0-1
url=https://github.com/Badmunda05/cppgram/releases/download/sdk-2.0.0-r1
cd "$out"
mkdir -p pool/main/c/cppgram
package() {
  local arch=$1 target=$2 sha=$3 prefix=/usr deps
  local stage="$work/$1" archive="$work/$2.tar.gz"
  if [[ $arch == aarch64 ]]; then
    prefix=/data/data/com.termux/files/usr
    deps='clang, make | ninja, cmake, pkg-config, nlohmann-json, libcurl, libsodium, libsqlite, zlib, mbedtls (>= 3.6), mbedtls (<< 4)'
  else
    deps='libc6 (>= 2.39), libstdc++6 (>= 13), g++ (>= 13) | clang, make | ninja-build, cmake (>= 3.20), pkg-config, nlohmann-json3-dev, libcurl4-openssl-dev | libcurl4-gnutls-dev, libsodium-dev, libsqlite3-dev, zlib1g-dev'
  fi
  curl -fLsS --proto '=https' --proto-redir '=https' --retry 3 "$url/cppgram-$target.tar.gz" -o "$archive"
  echo "$sha  $archive" | sha256sum -c -
  local root="$stage$prefix" sdk="$stage$prefix/lib/cppgram" config="$stage$prefix/lib/cmake/CppGram"
  mkdir -p "$stage/DEBIAN" "$sdk" "$config" "$root/share/doc/cppgram"
  tar -xzf "$archive" --no-same-owner -C "$sdk"
  [[ $(cat "$sdk/PLATFORM") == "$target" && $(cat "$sdk/RELEASE") == sdk-2.0.0-r1 ]]
  test -s "$sdk/lib/libcppgram.a" && test -s "$sdk/lib/libcppgram_botapi105.a" || exit 1
  cat "$sdk/share/licenses/cppgram/"{LICENSE,NOTICE} > "$root/share/doc/cppgram/copyright"
  for f in CppGramConfig cppgram-config; do
    if [[ $arch != aarch64 ]]; then
      echo 'set(MbedTLS_DIR "${CMAKE_CURRENT_LIST_DIR}/../../cppgram/lib/cmake/MbedTLS")' > "$config/$f.cmake"
    fi
    printf 'include("${CMAKE_CURRENT_LIST_DIR}/../../cppgram/lib/cmake/CppGram/%s.cmake")\n' "$f" >> "$config/$f.cmake"
  done
  cp "$sdk/lib/cmake/CppGram/"{CppGramConfigVersion,cppgram-config-version}.cmake "$config/"
  cat > "$stage/DEBIAN/control" <<CONTROL
Package: cppgram
Version: $version
Architecture: $arch
Maintainer: CppGram maintainers <Badmunda05@users.noreply.github.com>
Homepage: https://github.com/Badmunda05/cppgram
Section: libdevel
Priority: optional
Installed-Size: $(du -sk "$root" | cut -f1)
Depends: $deps
Description: C++20 Telegram Bot API and MTProto development kit
 Precompiled static libraries, headers and CMake package configuration.
CONTROL
  dpkg-deb --root-owner-group -Zxz -z4 --build "$stage" "pool/main/c/cppgram/cppgram_${version}_$arch.deb"
  local idx="dists/stable/main/binary-$arch"
  mkdir -p "$idx"
  dpkg-scanpackages --arch "$arch" pool /dev/null > "$idx/Packages"
  grep -Fxq "Architecture: $arch" "$idx/Packages"
  gzip -n -9 -c "$idx/Packages" > "$idx/Packages.gz"
}
package amd64 linux-x64 b113467b4e9d92784248741f8ea4630c9d32ae81063f0fd27f241316e5da340b
package arm64 linux-arm64 2ef5a3a2f1d6329ecdcc630518447ac927ecb4c7b3509d0f1d830e28eed5b70d
package aarch64 termux-arm64 4b4cf653101317ee252004d7b516326c9fa7803a8e1d700946db5d70c1b3d8f8
# A fresh key signs exactly one immutable snapshot. Never publish private material.
gpg --batch --pinentry-mode loopback --passphrase '' --quick-generate-key "CppGram APT $version <Badmunda05@users.noreply.github.com>" rsa3072 sign 0
gpg --batch --export > cppgram.gpg
sha256sum cppgram.gpg
cd dists/stable
{
  echo 'Origin: CppGram'
  echo 'Label: CppGram'
  echo 'Suite: stable'
  echo 'Codename: stable'
  echo 'Architectures: amd64 arm64 aarch64'
  echo 'Components: main'
  echo "Date: $(LC_ALL=C date -Ru)"
  echo 'SHA256:'
  for file in main/binary-*/Packages{,.gz}; do
    printf ' %s %16d %s\n' "$(sha256sum "$file" | cut -d' ' -f1)" "$(stat -c %s "$file")" "$file"
  done
} > Release
gpg --batch --digest-algo SHA256 --clearsign -o InRelease Release
gpg --batch --verify InRelease
