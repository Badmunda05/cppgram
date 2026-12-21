#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Static include-path check for the Bot API 10.5 layer. Resolves every quoted include against the file's directory,
# include/, src/ and the pinned vendored HTTP include directory, and reports unresolved names. Reads files only; compiles nothing.
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SCAN = [ROOT / "include/cppgram/botapi105", ROOT / "src/botapi105", ROOT / "tests/botapi105", ROOT / "examples/consumer/botapi105", ROOT / "examples/consumer/botapi105_webhook"]
SEARCH = [ROOT / "include", ROOT / "src", ROOT / "tests/botapi105", ROOT / "third_party/cpp-httplib"]


def resolve(name, here):
    for base in [here] + SEARCH:
        if (base / name).is_file():
            return True
    return False


def main():
    bad = []
    count = 0
    for folder in SCAN:
        for path in sorted(folder.rglob("*")):
            if path.suffix not in {".h", ".hpp", ".inc", ".cpp"}:
                continue
            for lineno, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
                m = re.match(r'\s*#\s*include\s+"([^"]+)"', line)
                if not m:
                    continue
                count += 1
                if not resolve(m.group(1), path.parent):
                    bad.append(f"{path.relative_to(ROOT)}:{lineno}: {m.group(1)}")
    print(f"quoted includes checked: {count}")
    for b in bad:
        print("UNRESOLVED", b)
    print("RESULT:", "PASS (static)" if not bad else "FAIL (static)")
    return 0 if not bad else 1


if __name__ == "__main__":
    sys.exit(main())
