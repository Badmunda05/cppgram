#!/usr/bin/env bash
# Per-user CMake discovery for the full SDK. Works from a standalone download.
set -euo pipefail
base=${CPPGRAM_HOME:-"$HOME/.local/share/cppgram"}
case ${1:-} in
  --unregister)
    for pkg in CppGram cppgram; do
      file="$HOME/.cmake/packages/$pkg/cppgram-sdk"
      if [[ -f "$file" && $(cat "$file") == "$base/discovery" ]]; then rm -- "$file"; fi
    done
    echo 'Removed SDK discovery entries. Installed files were kept.'
    exit 0 ;;
  --deps)
    if [[ ${PREFIX:-} == */com.termux/* ]]; then
      pkg install -y clang cmake make pkg-config curl nlohmann-json libcurl libsodium libsqlite zlib mbedtls tar gzip
    elif command -v apt-get >/dev/null; then
      admin=()
      if (( EUID != 0 )); then admin=(sudo); fi
      "${admin[@]}" apt-get update
      "${admin[@]}" apt-get install -y --no-install-recommends build-essential cmake pkg-config curl ca-certificates nlohmann-json3-dev libcurl4-openssl-dev libsodium-dev libsqlite3-dev zlib1g-dev
    else
      echo 'Install development dependencies as documented and run without --deps.' >&2; exit 2
    fi ;;
  '') ;;
  *) echo 'Usage: bash setup.sh [--deps|--unregister]' >&2; exit 2 ;;
esac
[[ $base == /* ]] || { echo 'Use an absolute CPPGRAM_HOME.' >&2; exit 2; }
command -v cmake >/dev/null || { echo 'Install CMake or rerun with --deps.' >&2; exit 2; }
export CPPGRAM_HOME="$base"
mkdir -p "$base"
tmp=$(mktemp -d "$base/.setup.XXXXXXXX")
trap 'rm -rf -- "$tmp"' EXIT
installer_sha=2ac004b660752b0d0fb14f9af0101483d299e29554dddb6dc3a8a3ae514bdd14
installer=$(dirname "$0")/install.sh
if ! echo "$installer_sha  $installer" | sha256sum -c --status 2>/dev/null; then
  installer="$tmp/install.sh"
  curl -fsSL --retry 2 --proto '=https' --proto-redir '=https' \
    https://raw.githubusercontent.com/Badmunda05/cppgram/06aa93fde625919854d34d492b8fa96cbacfd830/install.sh -o "$installer"
  echo "$installer_sha  $installer" | sha256sum -c -
fi
bash "$installer"
# Keep dependency hints local to this SDK. Do not change shell profiles
# or register the bundled MbedTLS as the default for unrelated projects.
mkdir -p "$base/discovery"
for pkg in CppGram cppgram; do
  config=CppGramConfig
  version=CppGramConfigVersion
  if [[ $pkg == cppgram ]]; then config=cppgram-config; version=cppgram-config-version; fi
  cat > "$tmp/$config.cmake" <<'CMAKE'
if(NOT MbedTLS_DIR AND EXISTS "${CMAKE_CURRENT_LIST_DIR}/../current/lib/cmake/MbedTLS/MbedTLSConfig.cmake")
  set(MbedTLS_DIR "${CMAKE_CURRENT_LIST_DIR}/../current/lib/cmake/MbedTLS")
endif()
CMAKE
  for f in "$config" "$version"; do
    printf 'include("${CMAKE_CURRENT_LIST_DIR}/../current/lib/cmake/CppGram/%s.cmake")\n' "$f" >> "$tmp/$f.cmake"
    mv -f "$tmp/$f.cmake" "$base/discovery/"
  done
  registry="$HOME/.cmake/packages/$pkg"
  mkdir -p "$registry"
  printf '%s\n' "$base/discovery" > "$tmp/entry"
  mv -f "$tmp/entry" "$registry/cppgram-sdk"
done
echo 'Registered for this user. New projects can use find_package(CppGram CONFIG REQUIRED).'
