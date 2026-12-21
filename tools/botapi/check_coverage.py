#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Static coverage check for the Bot API 10.5 layer. Reads files only; compiles and runs nothing.
# Compares the spec inventory with the generated declarations and prints a report.
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
INVENTORY = ROOT / "docs/independence/BOT_API_10_5_INVENTORY.md"
METHODS_H = ROOT / "include/cppgram/botapi105/generated/methods.h"
TYPES_H = ROOT / "include/cppgram/botapi105/generated/schema_types.h"


def inventory_methods():
    text = INVENTORY.read_text(encoding="utf-8")
    section = text.split("## Methods", 1)[1].split("\n## ", 1)[0]
    return re.findall(r"^\| `([A-Za-z]+)` \|", section, re.M)


def declared_methods():
    text = METHODS_H.read_text(encoding="utf-8")
    return set(re.findall(r"^inline [^\n]*?\b([A-Za-z]+)\(Client& client", text, re.M))


def declared_types():
    text = TYPES_H.read_text(encoding="utf-8")
    names = set(re.findall(r"^(?:struct|using) ([A-Za-z_][A-Za-z0-9_]*)", text, re.M))
    return names


def main():
    spec_methods = inventory_methods()
    declared = declared_methods()
    missing = [m for m in spec_methods if m not in declared]
    extra = sorted(declared - set(spec_methods))
    types = declared_types()
    print(f"spec methods: {len(spec_methods)}")
    print(f"declared methods: {len(declared)}")
    print(f"missing methods: {len(missing)} {missing}")
    print(f"extra methods: {len(extra)} {extra}")
    print(f"declared type names: {len(types)}")
    ok = not missing and not extra and len(spec_methods) == 194
    print("RESULT:", "PASS (static)" if ok else "FAIL (static)")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
