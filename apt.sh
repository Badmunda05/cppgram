#!/usr/bin/env bash
# Register only the signed CppGram snapshot. No SDK or toolchain is installed here.
set -euo pipefail
snapshot=fbd676d0f0bcb16541f0965804a4b08edc9dfdf0
key_sha=1c7b457ad7c23321b0efbec267a60a22cbfe83dfe84afc5f95052d2705154f0a
url="https://raw.githubusercontent.com/Badmunda05/cppgram/$snapshot"
arch=$(dpkg --print-architecture)
admin=()
if [[ ${PREFIX:-} == */com.termux/* ]]; then
  [[ $arch == aarch64 ]] || { echo "Requires ARM64 Termux with APT." >&2; exit 2; }
  etc="$PREFIX/etc/apt"
  command -v pkg >/dev/null
  cmd='pkg install cppgram'
else
  [[ $arch == amd64 || $arch == arm64 ]] || { echo "Requires Linux amd64 or arm64." >&2; exit 2; }
  libc=$(getconf GNU_LIBC_VERSION 2>/dev/null || :)
  [[ $libc =~ ^glibc\ 2\.([0-9]+)$ && ${BASH_REMATCH[1]} -ge 39 ]] || {
    echo 'Requires glibc 2.39+ (Ubuntu 24.04 or Debian 13).' >&2; exit 2; }
  etc=/etc/apt
  if (( EUID != 0 )); then admin=(sudo); fi
  cmd="${admin[*]:+sudo }apt install cppgram"
fi
key="$etc/keyrings/cppgram.gpg"
source_file="$etc/sources.list.d/cppgram.list"
pin="$etc/preferences.d/cppgram"
case ${1:-} in
  --remove)
    "${admin[@]}" rm -f -- "$source_file" "$pin" "$key"
    echo 'Removed the CppGram APT source. Installed packages were kept.'
    exit 0 ;;
  '') ;;
  *) echo 'Usage: bash apt.sh [--remove]' >&2; exit 2 ;;
esac
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
curl --proto '=https' --proto-redir '=https' -fsSL --retry 3 "$url/cppgram.gpg" -o "$tmp/key"
echo "$key_sha  $tmp/key" | sha256sum -c -
printf 'deb [arch=%s signed-by=%s] %s stable main\n' "$arch" "$key" "$url" > "$tmp/source"
cat > "$tmp/pin" <<'PIN'
Package: cppgram
Pin: release o=CppGram
Pin-Priority: 500

Package: *
Pin: release o=CppGram
Pin-Priority: -1
PIN
"${admin[@]}" mkdir -p "$etc/keyrings" "$etc/sources.list.d" "$etc/preferences.d"
"${admin[@]}" install -m 0644 "$tmp/key" "$key"
"${admin[@]}" install -m 0644 "$tmp/pin" "$pin"
"${admin[@]}" install -m 0644 "$tmp/source" "$source_file"
"${admin[@]}" apt-get -o APT::Update::Error-Mode=any update
apt-cache policy cppgram | grep -F "$snapshot" >/dev/null || { echo 'CppGram package index unavailable.' >&2; exit 1; }
echo "Repository ready. Run $cmd"
