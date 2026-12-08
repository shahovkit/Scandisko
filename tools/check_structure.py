#!/usr/bin/env python3
"""Structure checks for Scandisko's sources. Python standard library only.

Every build runs it first (CMake target `check-structure`), and it fails the
build with `file:line: message` for each broken rule:

  * Every file under src/ belongs to a known layer folder.
  * Project includes are written as paths from src/ ("core/scan_tree.h") and
    name a file that exists.
  * A layer includes only itself and the layers below it (LAYERS), and inside
    ui/ a folder includes only itself and the folders below it (UI_LEVELS).

The libraries in CMake link along the same lines, but CMake can't stop an
include: all of them share src/ as the include root. This check does.

  python tools/check_structure.py [--source-dir <repo root>]
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

# layer -> the other layers its files may include. Keep in step with the
# target_link_libraries() calls in src/<layer>/CMakeLists.txt.
LAYERS: dict[str, set[str]] = {
    "app": {"ui", "state", "platform", "audio", "i18n", "core"},
    "ui": {"state", "platform", "audio", "i18n", "core"},
    "state": {"scanner", "platform", "audio", "i18n", "core"},
    "scanner": {"core"},
    "platform": {"i18n"},
    "audio": set(),
    "i18n": set(),
    "core": set(),
}

# Folders inside ui/, lowest first: a folder includes its own files and those
# of lower levels only. Files directly in ui/ (layout_metrics.h) are level 0.
UI_LEVELS: dict[str, int] = {
    "": 0,
    "style": 0,
    "controls": 1,
    "chart": 1,
    "pages": 2,
    "dialogs": 2,
}

SOURCE_SUFFIXES = {".h", ".cpp", ".mm"}
INCLUDE_RE = re.compile(r'^\s*#\s*include\s*"([^"]+)"')


def ui_folder(rel: str) -> str:
    """'ui/pages/scan_page.h' -> 'pages'; 'ui/layout_metrics.h' -> ''."""
    parts = rel.split("/")
    return parts[1] if len(parts) > 2 else ""


def check_include(rel: str, target: str, src: Path) -> str | None:
    """The problem with `rel` including `target`, or None."""
    if not (src / target).is_file():
        return f'"{target}" is not a file under src/ (write includes as paths from src/)'
    layer, target_layer = rel.split("/")[0], target.split("/")[0]
    if target_layer != layer and target_layer not in LAYERS[layer]:
        allowed = ", ".join(sorted(LAYERS[layer])) or "no other layer"
        return f"{layer}/ may not include {target_layer}/ (it may use: {allowed})"
    if layer == "ui" and target_layer == "ui":
        own, other = ui_folder(rel), ui_folder(target)
        if other != own and UI_LEVELS[other] >= UI_LEVELS[own]:
            return (f"ui/{own or ''} may not include ui/{other}/: inside ui/, folders build on "
                    "style/ and layout_metrics.h, then controls/ and chart/, then pages/ and dialogs/")
    return None


def check(root: Path) -> list[str]:
    src = root / "src"
    problems: list[str] = []
    for path in sorted(p for p in src.rglob("*") if p.suffix in SOURCE_SUFFIXES):
        rel = path.relative_to(src).as_posix()
        where = f"src/{rel}"
        parts = rel.split("/")
        if len(parts) < 2 or parts[0] not in LAYERS:
            problems.append(f"{where}:1: not in a layer folder ({', '.join(LAYERS)})")
            continue
        if parts[0] == "ui" and ui_folder(rel) not in UI_LEVELS:
            problems.append(f"{where}:1: unknown ui/ folder (known: {', '.join(k for k in UI_LEVELS if k)})")
            continue
        lines = path.read_text(encoding="utf-8").splitlines()
        for number, line in enumerate(lines, start=1):
            match = INCLUDE_RE.match(line)
            if not match:
                continue
            problem = check_include(rel, match.group(1), src)
            if problem:
                problems.append(f"{where}:{number}: {problem}")
    return problems


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--source-dir", type=Path, default=Path(__file__).resolve().parent.parent,
                        help="the repository root (default: this script's ../)")
    args = parser.parse_args()
    problems = check(args.source_dir.resolve())
    for problem in problems:
        print(problem)
    if problems:
        print(f"check_structure: {len(problems)} problem(s); the rules are in tools/check_structure.py")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
