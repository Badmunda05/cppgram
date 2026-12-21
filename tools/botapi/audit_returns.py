#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Static audit of method return types. Reads the extractor's spec JSON and methods.h, runs no code under test.
# For each method, derives the return type from the description's return sentence and compares it with the
# generated C++ return type. Mismatches are listed for manual review against the supplied spec text.
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SCALARS = {"String": "std::string", "Integer": "std::int64_t", "Float": "double", "Boolean": "bool", "True": "bool"}


def known_types(spec):
    return {e["name"] for e in spec["entries"] if e["kind"] == "type"}


def union_names(types_h):
    return set(re.findall(r"^using ([A-Za-z]+) = std::variant", types_h, re.M))


def expected(desc, types, unions):
    sentences = re.findall(r"[^.]*(?:[Oo]n success|[Rr]eturns?)[^.]*\.", desc)
    text = " ".join(sentences)
    if not text:
        return None
    array = bool(re.search(r"\bArray of\b", text))
    if re.search(r"\bTrue\b", text) and re.search(r"\bor\b|otherwise", text) and re.search(r"\b[A-Z][A-Za-z]+ (?:object )?is returned", text):
        pass
    found = []
    for word in re.findall(r"\b[A-Z][A-Za-z0-9]+\b", text):
        if word in types and word not in found:
            found.append(word)
    if not found:
        if re.search(r"\bTrue\b", text):
            return "bool"
        for scalar, cpp in SCALARS.items():
            if re.search(r"\b" + scalar + r"\b", text):
                return cpp
        return None
    name = found[0]
    mixed_true = bool(re.search(r"\bTrue\b", text)) and "otherwise" in text
    if name in unions:
        base = name
    else:
        base = "std::shared_ptr<" + name + ">"
    if array:
        base = "std::vector<" + (name if name in unions else "std::shared_ptr<" + name + ">") + ">"
    if mixed_true:
        return "std::variant<" + base + ", bool>"
    return base


def generated_returns(methods_h):
    out = {}
    for m in re.finditer(r"^inline (.+?) (\w+)\(Client& client", methods_h, re.M):
        out[m.group(2)] = m.group(1).strip()
    return out


def main():
    spec = json.loads(Path(sys.argv[1]).read_text(encoding="utf-8"))
    types = known_types(spec)
    types_h = (ROOT / "include/cppgram/botapi105/generated/schema_types.h").read_text(encoding="utf-8")
    unions = union_names(types_h)
    gen = generated_returns((ROOT / "include/cppgram/botapi105/generated/methods.h").read_text(encoding="utf-8"))
    mismatches, unresolved, ok = [], [], 0
    for e in spec["entries"]:
        if e["kind"] != "method":
            continue
        name = e["name"]
        want = expected(e.get("description", "") or "", types, unions)
        got = gen.get(name)
        if want is None:
            unresolved.append(name)
        elif got is None:
            mismatches.append((name, want, "NOT GENERATED"))
        elif want.replace(" ", "") == got.replace(" ", ""):
            ok += 1
        else:
            mismatches.append((name, want, got))
    print(f"methods: {len(gen)}  matched: {ok}  mismatched: {len(mismatches)}  unresolved: {len(unresolved)}")
    for name, want, got in mismatches:
        print(f"MISMATCH {name}: spec-derived={want} generated={got}")
    print("UNRESOLVED (manual review):", ", ".join(unresolved))
    return 0


if __name__ == "__main__":
    sys.exit(main())
