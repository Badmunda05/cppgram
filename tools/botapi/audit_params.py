#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Static audit of method parameters. Compares each method's spec rows with its generated *Params struct:
# field presence, Optional/required flag, and a coarse type check. Reads files only; runs nothing.
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def params_structs(text):
    out = {}
    for m in re.finditer(r"^struct (\w+Params) \{\n(.*?)^\};", text, re.M | re.S):
        fields = {}
        for line in m.group(2).splitlines():
            f = re.match(r"\s+(.+?)\s+(\w+)\{\}?;", line) or re.match(r"\s+(.+?)\s+(\w+)\{[^}]*\};", line)
            if f:
                fields[f.group(2)] = f.group(1).strip()
        out[m.group(1)] = fields
    return out


def is_optional_decl(decl):
    # An optional spec field must be representable as absent: std::optional, shared_ptr (null) or vector (empty).
    return decl.startswith(("std::optional<", "std::shared_ptr<", "std::vector<"))


def main():
    spec = json.loads(Path(sys.argv[1]).read_text(encoding="utf-8"))
    structs = params_structs((ROOT / "include/cppgram/botapi105/generated/schema_types.h").read_text(encoding="utf-8"))
    problems = 0
    checked = 0
    for e in spec["entries"]:
        if e["kind"] != "method" or not e.get("rows"):
            continue
        pname = e["name"][0].upper() + e["name"][1:] + "Params"
        fields = structs.get(pname)
        if fields is None:
            print(f"NO STRUCT {pname} for {e['name']}")
            problems += 1
            continue
        checked += 1
        for row in e["rows"]:
            fname, stype, req, _ = row[0], row[1], row[2], row[3]
            if fname not in fields:
                print(f"MISSING FIELD {e['name']}.{fname}")
                problems += 1
                continue
            decl = fields[fname]
            optional_in_spec = req.lower().startswith("optional")
            if optional_in_spec and not is_optional_decl(decl):
                print(f"REQUIRED IN C++ BUT OPTIONAL IN SPEC {e['name']}.{fname}: {decl}")
                problems += 1
            if stype == "Integer" and "int64_t" not in decl and "variant" not in decl:
                print(f"INTEGER TYPE {e['name']}.{fname}: {decl}")
                problems += 1
        spec_names = {r[0] for r in e["rows"]}
        for extra in set(fields) - spec_names - {"attachments"}:
            print(f"EXTRA FIELD {e['name']}.{extra}")
            problems += 1
    print(f"methods checked: {checked}  problems: {problems}")
    return 0 if problems == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
