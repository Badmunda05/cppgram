#!/usr/bin/env bash
# CppGram TL generator regression test runner.
#
# Usage: run_regression.sh <cppgram_tl_codegen_binary> <fixtures_dir> <work_dir>
#
# Runs the generator against each fixture .tl file, then checks expected output
# properties. Exits non-zero on any failure. All output goes to stdout/stderr.
#
# NOT COMPILED OR RUN in the write-only implementation phase.
# See docs/independence/VALIDATION_PENDING.md (V-TL-GEN-*).
set -euo pipefail

BINARY="$1"
FIXTURES="$2"
WORK="$3"

pass=0
fail=0

run_test() {
    local name="$1"
    local tl_file="$2"
    local check_fn="$3"

    local out_dir="$WORK/$name"
    local hdr="$out_dir/gen.h"
    mkdir -p "$out_dir/impl"

    if ! "$BINARY" "$hdr" "$out_dir/impl" "$tl_file" > "$out_dir/stdout.txt" 2> "$out_dir/stderr.txt"; then
        echo "FAIL [$name]: generator exited non-zero"
        cat "$out_dir/stderr.txt"
        fail=$((fail+1))
        return
    fi

    if ! "$check_fn" "$hdr" "$out_dir/impl" "$out_dir/stdout.txt" "$out_dir/stderr.txt"; then
        fail=$((fail+1))
        return
    fi

    echo "PASS [$name]"
    pass=$((pass+1))
}

# --- basic_types ---
check_basic_types() {
    local hdr="$1"
    grep -q 'static constexpr std::uint32_t kId = 0x0001cafeu' "$hdr" || { echo "FAIL [basic_types]: missing kId"; return 1; }
    grep -q 'std::int32_t x' "$hdr" || { echo "FAIL [basic_types]: missing int32_t x"; return 1; }
    grep -q 'std::int32_t y' "$hdr" || { echo "FAIL [basic_types]: missing int32_t y"; return 1; }
}
run_test "basic_types" "$FIXTURES/basic_types.tl" check_basic_types

# --- flags_and_flags2 ---
check_flags_and_flags2() {
    local hdr="$1"
    # Must have both flags and flags2 fields
    grep -q 'std::optional<bool> bold' "$hdr" || grep -q 'bool bold' "$hdr" || { echo "FAIL [flags_and_flags2]: missing bold field"; return 1; }
    # flags2.0?string → optional<std::string>
    grep -q 'std::optional<std::string> link' "$hdr" || { echo "FAIL [flags_and_flags2]: missing link field"; return 1; }
    # Bool field → optional<bool> or bool
    grep -q 'std::optional<bool> preview' "$hdr" || { echo "FAIL [flags_and_flags2]: missing preview field"; return 1; }
}
run_test "flags_and_flags2" "$FIXTURES/flags_and_flags2.tl" check_flags_and_flags2

# --- bool_ctors_skipped ---
check_bool_ctors_skipped() {
    local hdr="$1"
    # boolFalse and boolTrue must NOT appear as struct definitions
    grep -q 'struct boolFalse' "$hdr" && { echo "FAIL [bool_ctors_skipped]: boolFalse struct generated"; return 1; }
    grep -q 'struct boolTrue' "$hdr" && { echo "FAIL [bool_ctors_skipped]: boolTrue struct generated"; return 1; }
    # No abstract Bool variant (would look like: struct Bool {)
    grep -q '^struct Bool {' "$hdr" && { echo "FAIL [bool_ctors_skipped]: abstract Bool struct generated"; return 1; }
    # The toggle constructor that uses Bool as a field must be present
    grep -q 'struct toggle' "$hdr" || { echo "FAIL [bool_ctors_skipped]: toggle struct missing"; return 1; }
    grep -q 'bool value' "$hdr" || { echo "FAIL [bool_ctors_skipped]: toggle bool value field missing"; return 1; }
}
run_test "bool_ctors_skipped" "$FIXTURES/bool_ctors_skipped.tl" check_bool_ctors_skipped

# --- test_prefix_skipped ---
check_test_prefix_skipped() {
    local hdr="$1"
    # test.useConfigSimple must not appear as a struct (it has no #id)
    grep -q 'struct test_useConfigSimple' "$hdr" && { echo "FAIL [test_prefix_skipped]: test_useConfigSimple struct generated"; return 1; }
    return 0
}
run_test "test_prefix_skipped" "$FIXTURES/test_prefix_skipped.tl" check_test_prefix_skipped

# Conflicting declarations sharing a constructor ID must fail closed.
mkdir -p "$WORK/conflict/impl"
if "$BINARY" "$WORK/conflict/gen.h" "$WORK/conflict/impl" "$FIXTURES/duplicate_id_skipped.tl" 2>"$WORK/conflict/error" ||
   ! grep -q 'conflicting constructor id' "$WORK/conflict/error"; then
    echo "FAIL [conflicting_id_rejected]"
    fail=$((fail+1))
else
    echo "PASS [conflicting_id_rejected]"
    pass=$((pass+1))
fi
printf '%s\n' 'widgetA#deadbeef name:string = Widget;' 'widgetA#deadbeef name:string = Widget;' > "$WORK/repeated.tl"
check_repeated() {
    test "$(grep -c 'struct widgetA {' "$1")" = 1
}
run_test "identical_duplicate" "$WORK/repeated.tl" check_repeated

# --- explicit_id_required ---
check_explicit_id_required() {
    local hdr="$1"
    grep -q 'static constexpr std::uint32_t kId = 0xcafe1234u' "$hdr" || { echo "FAIL [explicit_id_required]: kId not found"; return 1; }
    grep -q 'struct explicitWidget' "$hdr" || { echo "FAIL [explicit_id_required]: struct missing"; return 1; }
}
run_test "explicit_id_required" "$FIXTURES/explicit_id_required.tl" check_explicit_id_required

# --- vector_types ---
check_vector_types() {
    local hdr="$1"
    # boxedList: Vector<Item> → std::vector<std::shared_ptr<tl::Item>>
    grep -q 'std::vector<std::shared_ptr<tl::item>>' "$hdr" || \
    grep -q 'std::vector<std::shared_ptr<tl::Item>>' "$hdr" || \
        { echo "FAIL [vector_types]: boxed vector field missing"; return 1; }
    # bareList: vector<Item> → std::vector<std::shared_ptr<tl::item>>
    # (bare vector uses the same C++ type; both map to shared_ptr elements)
    grep -q 'struct bareList' "$hdr" || { echo "FAIL [vector_types]: bareList struct missing"; return 1; }
}
run_test "vector_types" "$FIXTURES/vector_types.tl" check_vector_types

# --- bytes_string_disambiguation ---
check_bytes_string_disambiguation() {
    local hdr="$1"
    grep -q 'Bytes auth_key' "$hdr" || { echo "FAIL [bytes_string_disambiguation]: Bytes field missing"; return 1; }
    grep -q 'std::string username' "$hdr" || { echo "FAIL [bytes_string_disambiguation]: string field missing"; return 1; }
}
run_test "bytes_string_disambiguation" "$FIXTURES/bytes_string_disambiguation.tl" check_bytes_string_disambiguation

# --- function_vs_type ---
check_function_vs_type() {
    local hdr="$1"
    # myObject must be in types namespace
    grep -q 'namespace types' "$hdr" || { echo "FAIL [function_vs_type]: types namespace missing"; return 1; }
    # getObject must be in functions namespace and have read_result
    grep -q 'namespace functions' "$hdr" || { echo "FAIL [function_vs_type]: functions namespace missing"; return 1; }
    grep -q 'static Result read_result' "$hdr" || { echo "FAIL [function_vs_type]: read_result missing"; return 1; }
    grep -q 'static.*read_body' "$hdr" || { echo "FAIL [function_vs_type]: read_body missing"; return 1; }
}
run_test "function_vs_type" "$FIXTURES/function_vs_type.tl" check_function_vs_type

# --- summary ---
echo ""
echo "Results: $pass passed, $fail failed"
[ "$fail" -eq 0 ] || exit 1
