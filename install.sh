#!/usr/bin/env bash
set -euo pipefail
release=sdk-2.0.0-r1
case $(uname -m) in
  aarch64|arm64) arch=arm64 ;;
  x86_64) arch=x64 ;;
  *) echo "Unsupported architecture. See README for source builds." >&2; exit 2 ;;
esac
if [[ ${PREFIX:-} == */com.termux/* || $(uname -o) == Android ]]; then
  [[ $arch == arm64 ]] || { echo 'Termux requires ARM64' >&2; exit 2; }
  os=termux
else
  os=linux
  libc=$(getconf GNU_LIBC_VERSION 2>/dev/null || :)
  [[ $(uname -s) == Linux && $libc =~ ^glibc\ 2\.([0-9]+)$ && ${BASH_REMATCH[1]} -ge 39 ]] || {
    echo 'Linux packages require glibc 2.39+ (Ubuntu 24.04 or Debian 13). See README for source builds.' >&2; exit 2; }
fi
base=${CPPGRAM_HOME:-"$HOME/.local/share/cppgram"}
target="$os-$arch"
file="cppgram-$target.tar.gz"
url="https://github.com/Badmunda05/cppgram/releases/download/$release"
mkdir -p "$base"
tmp=$(mktemp -d "$base/.install.XXXXXXXX")
trap 'rm -rf -- "$tmp"' EXIT
for item in "$file.sha256" "$file"; do
  if [[ -n ${CPPGRAM_PACKAGE_DIR:-} ]]; then
    cp -- "$CPPGRAM_PACKAGE_DIR/$item" "$tmp/$item"
  else
    curl --proto '=https' --proto-redir '=https' --retry 2 -fsSL "$url/$item" -o "$tmp/$item" ||
      { echo "Missing or unavailable $release/$item. Check GitHub Releases. No compilation attempted." >&2; exit 1; }
  fi
done
cd "$tmp"
read -r hash _ < "$file.sha256"
[[ $hash =~ ^[0-9a-f]{64}$ ]]
echo "$hash  $file" | sha256sum -c -
mkdir sdk
tar xzf "$file" -C sdk
[[ $(cat sdk/PLATFORM) == "$target" && $(cat sdk/RELEASE) == "$release" ]]
for f in lib/cmake/CppGram/CppGramConfig.cmake lib/libcppgram.a lib/libcppgram_botapi105.a include/cppgram/client.h; do
  test -s "sdk/$f" || { echo "Missing $f" >&2; exit 1; }
done
name="$release-$target-${hash:0:16}"
if [[ ! -d ../$name ]]; then mv -T sdk "../$name"; fi
ln -s "$name" current
mv -Tf current ../current
echo "CppGram ready. Configure with -DCMAKE_PREFIX_PATH=$base/current"
