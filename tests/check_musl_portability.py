#!/usr/bin/env python3
"""Static POSIX / Alpine musl portability verifier across all Kinora C sources."""

import os
import re
import sys

ROOT_DIR = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
SRC_DIRS = ("system", "ui", "applications", "compositor", "tests")

FORBIDDEN_PATTERNS = [
    (re.compile(r"#\s*include\s*<(?:execinfo|error|gnu/|sys/cdefs|features)\.h>"), "glibc-specific header"),
    (re.compile(r"\busleep\s*\("), "obsolete non-POSIX usleep(); use nanosleep()"),
    (re.compile(r"\b__GLIBC__\b"), "glibc-conditional macro"),
    (re.compile(r"\bbacktrace(?:_symbols)?\s*\("), "glibc backtrace() symbol"),
]


def main() -> int:
    checked = 0
    errors = []
    for sub in SRC_DIRS:
        base = os.path.join(ROOT_DIR, sub)
        for root, _, files in os.walk(base):
            for name in sorted(files):
                if not name.endswith((".c", ".h")):
                    continue
                path = os.path.join(root, name)
                checked += 1
                with open(path, "r", encoding="utf-8") as f:
                    for lineno, line in enumerate(f, 1):
                        for pat, msg in FORBIDDEN_PATTERNS:
                            if pat.search(line):
                                errors.append(f"{os.path.relpath(path, ROOT_DIR)}:{lineno}: {msg}")

    if errors:
        for e in errors:
            print(f"[FAIL] {e}", file=sys.stderr)
        return 1

    print(f"[PASS] musl/POSIX portability check clean across {checked} C/H files.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
