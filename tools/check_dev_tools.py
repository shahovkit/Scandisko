#!/usr/bin/env python3
"""Checks that a built Scandisko holds the developer tools only when it should.
Python standard library only.

Builds without SCANDISKO_DEV_TOOLS must contain no trace of them: no Settings
checkbox, no translation, no AppState or ScanEngine member. ctest runs this on
the built executable (test `dev_tools_absent`); a developer build runs it the
other way round (`dev_tools_present`), which proves the search finds them.

It searches the binary, case-insensitively, for each word in NEEDLES, as
UTF-8 (moc's names: setEndlessScan) and as UTF-16 (the translation table:
u"settings.endless_scan").

  python tools/check_dev_tools.py <executable> --expect absent|present
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

# One word every developer tool's names and strings contain. A new tool adds
# its own.
NEEDLES = {
    "endless scan": "endless",
}


def found(data: bytes, word: str) -> list[str]:
    """The encodings `word` appears in, ignoring ASCII case."""
    lowered = data.lower()
    encodings = ("utf-8", "utf-16-le")
    return [encoding for encoding in encodings if word.lower().encode(encoding) in lowered]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("binary", type=Path, help="the built executable")
    parser.add_argument("--expect", choices=("absent", "present"), required=True)
    args = parser.parse_args()
    data = args.binary.read_bytes()
    problems: list[str] = []
    for tool, word in NEEDLES.items():
        encodings = found(data, word)
        if args.expect == "absent" and encodings:
            problems.append(f"{args.binary}: the {tool} is built in: '{word}' found as {', '.join(encodings)}; "
                            "its code belongs inside #ifdef SCANDISKO_DEV_TOOLS")
        elif args.expect == "present" and not encodings:
            problems.append(f"{args.binary}: SCANDISKO_DEV_TOOLS is on, but '{word}' ({tool}) is not in the "
                            "binary; the search in tools/check_dev_tools.py no longer finds it")
    for problem in problems:
        print(problem)
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
