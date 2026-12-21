#!/usr/bin/env bash
# Focused Linux smoke checks without a live account. Requires GCC, Python,
# GNU linker section garbage collection and the OpenSSL development package.
set -euo pipefail
cd "$(dirname "$0")/.."
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
compiler="${CXX:-g++}"
# GCC emits large unoptimized variant visitors for generated Layer 233 types.
# Keep assert checks enabled and pipe assembly directly to the assembler.
flags=(-std=c++20 -Os -g0 -pipe -Iinclude -Isrc/mtproto -ffunction-sections -fdata-sections)
if ! sha256sum -c --quiet schema/SHA256SUMS.txt; then
    echo "Prepare the schema first. See schema/README.md." >&2
    exit 1
fi
python3 tools/check_cmake_sources.py
python3 tools/botapi/check_includes.py
python3 tools/botapi/check_coverage.py
bash tools/check_version.sh
"$compiler" -std=c++17 tools/tl_codegen/tl_codegen.cpp -o "$tmp/gen"
bash tools/check_schema.sh "$tmp/gen"
bash tests/tl_codegen/run_regression.sh "$tmp/gen" tests/tl_codegen "$tmp/regression"
"$compiler" "${flags[@]}" -fsyntax-only src/mtproto/public*.cpp src/mtproto/session.cpp tests/public_{client,phase4}_compile.cpp
smoke() {
    local name="$1"
    shift
    "$compiler" "${flags[@]}" "tests/public_$name.cpp" "$@" -Wl,--gc-sections -o "$tmp/$name"
    "$tmp/$name"
}
smoke client_smoke
smoke phase4_smoke
smoke phase8_smoke src/mtproto/public_cdn_session.cpp
smoke cdn_smoke tools/public_cdn_openssl_backend.cpp src/mtproto/crypto.cpp -lcrypto
smoke version_smoke src/errors.cpp
for file in src/mtproto/tl.cpp src/mtproto/schema/api_impl_{0,1,3,4,6,8,9,10,15,16}.cpp; do
    "$compiler" "${flags[@]}" -c "$file" -o "$tmp/$(basename "$file").o"
done
smoke session_smoke "$tmp"/*.o
smoke media_wire "$tmp"/*.o
smoke keyboard_wire "$tmp"/*.o
"$compiler" "${flags[@]}" tests/config_provenance_smoke.cpp "$tmp"/*.o -Wl,--gc-sections -o "$tmp/config"
"$tmp/config"
