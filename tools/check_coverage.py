#!/usr/bin/env python3
"""Checks line coverage against a floor per layer. Python standard library only.

The CMake target `coverage` (cmake/Coverage.cmake) runs the tests in an
instrumented build, writes a Cobertura report (Microsoft.CodeCoverage.Console
on Windows, gcovr on macOS and Linux) and then runs this. It sums the covered
lines of each layer's files and fails when a layer is below its floor (FLOORS),
naming the layer and its worst files.

With --test-results (ctest's JUnit report) it fails on a failed test too:
Microsoft's collector exits 0 whatever the tests return.

Every .cpp/.mm the build compiles inside a floored layer counts, from
compile_commands.json: a new file no test reaches fails its layer too. The rest
of ui/, app/ and platform/ have no floor (painting, window
chrome and OS dialogs are checked by running the app).

Floors only ever go up.

It also prints the overall coverage: every line under src/ the tests' code
holds, floored or not. With --badge it writes that figure as a shields.io
endpoint file (https://shields.io/badges/endpoint-badge), which CI publishes
for the README's coverage badge.

  python tools/check_coverage.py --report <coverage.xml> --source-dir <repo root>
                                 --build-dir <build dir> [--test-results <junit.xml>]
                                 [--details] [--badge <coverage-badge.json>]
"""

from __future__ import annotations

import argparse
import json
import os
import sys
import xml.etree.ElementTree as ET
from dataclasses import dataclass, field
from pathlib import Path


@dataclass(frozen=True)
class Floor:
    name: str
    prefixes: tuple[str, ...]  # paths from src/; a folder ends in "/", a file stem in "."
    percent: float


FLOORS = (
    Floor("core/", ("core/",), 95.0),
    Floor("i18n/", ("i18n/",), 95.0),
    Floor("ui/chart/ segment layout", ("ui/chart/sunburst_layout.",), 90.0),
    Floor("state/", ("state/",), 80.0),
    Floor("scanner/", ("scanner/",), 80.0),
    Floor("platform/file_ops", ("platform/file_ops.",), 80.0),
)
WORST_FILES = 3


@dataclass
class FileLines:
    covered: set[int] = field(default_factory=set)
    uncovered: set[int] = field(default_factory=set)

    def add(self, line: int, hits: int) -> None:
        if hits > 0:
            self.covered.add(line)
            self.uncovered.discard(line)
        elif line not in self.covered:
            self.uncovered.add(line)

    @property
    def total(self) -> int:
        return len(self.covered) + len(self.uncovered)


def norm(path: Path) -> str:
    return os.path.normcase(os.path.normpath(str(path)))


def src_relative(path: Path, src: Path) -> str | None:
    """`path` as a path from src/ with forward slashes, or None outside src/."""
    rel = os.path.relpath(norm(path), norm(src))
    if rel.startswith("..") or os.path.isabs(rel):
        return None
    return rel.replace(os.sep, "/")


def read_report(report: Path, src: Path) -> dict[str, FileLines]:
    """Covered and uncovered lines per file under src/. A line is covered when
    any test binary ran it (a file shows up once per binary and template)."""
    root = ET.parse(report).getroot()
    # gcovr writes paths relative to <sources>; Microsoft's collector absolute.
    bases = [Path(s.text.strip()) for s in root.iter("source") if s.text and s.text.strip()]
    files: dict[str, FileLines] = {}
    for cls in root.iter("class"):
        filename = Path(cls.get("filename", ""))
        candidates = [filename] if filename.is_absolute() else [b / filename for b in bases] or [filename]
        rel = next((r for r in (src_relative(c, src) for c in candidates) if r), None)
        if rel is None:
            continue
        lines = files.setdefault(rel, FileLines())
        for line in cls.iter("line"):
            lines.add(int(line.get("number", "0")), int(line.get("hits", "0")))
    return files


def compiled_sources(build_dir: Path, src: Path) -> set[str]:
    """The .cpp/.mm files under src/ the build compiles (this platform's only)."""
    with open(build_dir / "compile_commands.json", encoding="utf-8") as f:
        entries = json.load(f)
    out = set()
    for entry in entries:
        path = Path(entry["directory"], entry["file"])
        rel = src_relative(path, src)
        if rel and path.suffix in (".cpp", ".mm"):
            out.add(rel)
    return out


def in_floor(rel: str, floor: Floor) -> bool:
    return any(rel.startswith(prefix) for prefix in floor.prefixes)


def percent(covered: int, total: int) -> float:
    return 100.0 * covered / total if total else 100.0


def ranges(lines: set[int]) -> str:
    """1,2,3,7 -> "1-3, 7"."""
    out: list[tuple[int, int]] = []
    for n in sorted(lines):
        if out and out[-1][1] == n - 1:
            out[-1] = (out[-1][0], n)
        else:
            out.append((n, n))
    return ", ".join(f"{a}-{b}" if a != b else f"{a}" for a, b in out)


def check(files: dict[str, FileLines], compiled: set[str], details: bool) -> list[str]:
    problems = []
    print(f"{'layer':<28}{'lines':>13}{'coverage':>10}{'floor':>8}")
    for floor in FLOORS:
        members = {rel: lines for rel, lines in files.items() if in_floor(rel, floor)}
        unreached = sorted(rel for rel in compiled if in_floor(rel, floor) and rel not in members)
        covered = sum(len(lines.covered) for lines in members.values())
        total = sum(lines.total for lines in members.values())
        measured = percent(covered, total)
        ok = measured >= floor.percent and not unreached
        shown = f"{measured:>9.1f}%" if total else f"{'-':>10}"
        print(f"{floor.name:<28}{f'{covered}/{total}':>13}{shown}{floor.percent:>7.0f}%"
              f"{'' if ok else '  FAIL'}")
        if details:
            for rel, lines in sorted(members.items()):
                print(f"    src/{rel}: {percent(len(lines.covered), lines.total):.1f}%"
                      + (f", uncovered {ranges(lines.uncovered)}" if lines.uncovered else ""))
        for rel in unreached:
            problems.append(f"src/{rel}:1: coverage: no test runs any of its code "
                            f"(it counts toward {floor.name}, floor {floor.percent:.0f}%)")
        if measured < floor.percent:
            worst = sorted(members.items(), key=lambda item: -len(item[1].uncovered))[:WORST_FILES]
            listing = "; ".join(f"src/{rel} {percent(len(lines.covered), lines.total):.1f}% "
                                f"({len(lines.uncovered)} lines uncovered)"
                                for rel, lines in worst if lines.uncovered)
            problems.append(f"coverage: {floor.name} is at {measured:.1f}% ({covered} of {total} lines), "
                            f"below its floor of {floor.percent:.0f}%. Most uncovered: {listing}")
    return problems


def failed_tests(results: Path) -> list[str]:
    """Problems for the tests ctest's JUnit report doesn't show as passed."""
    if not results.is_file():
        return [f"{results}: coverage: no test results (did ctest run?)"]
    cases = list(ET.parse(results).getroot().iter("testcase"))
    if not cases:
        return [f"{results}: coverage: ctest ran no tests"]
    return [f"{results}: coverage: test {case.get('name')} failed under the collector"
            for case in cases
            if case.get("status") != "run" or case.find("failure") is not None or case.find("error") is not None]


def overall(files: dict[str, FileLines]) -> float:
    return percent(sum(len(f.covered) for f in files.values()), sum(f.total for f in files.values()))


def write_badge(path: Path, coverage: float) -> None:
    """A shields.io endpoint file: the figure, colored like Codecov's badges."""
    steps = ((90, "brightgreen"), (80, "green"), (70, "yellowgreen"), (60, "yellow"), (50, "orange"))
    color = next((name for limit, name in steps if coverage >= limit), "red")
    badge = {"schemaVersion": 1, "label": "coverage", "message": f"{coverage:.0f}%", "color": color}
    path.write_text(json.dumps(badge) + "\n", encoding="utf-8")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--report", type=Path, required=True, help="Cobertura XML")
    parser.add_argument("--source-dir", type=Path, required=True, help="the repository root")
    parser.add_argument("--build-dir", type=Path, required=True, help="holds compile_commands.json")
    parser.add_argument("--test-results", type=Path, help="ctest's JUnit report (--output-junit)")
    parser.add_argument("--details", action="store_true", help="per-file coverage and uncovered lines")
    parser.add_argument("--badge", type=Path, help="write the overall figure as a shields.io endpoint file")
    args = parser.parse_args()

    if not args.report.is_file():
        print(f"{args.report}: coverage: no report (did the tests run under the collector?)")
        return 1
    src = args.source_dir.resolve() / "src"
    files = read_report(args.report, src)
    if not files:
        print(f"{args.report}: coverage: the report has no file under {src}")
        return 1
    problems = failed_tests(args.test_results) if args.test_results else []
    problems += check(files, compiled_sources(args.build_dir, src), args.details)
    total = overall(files)
    print(f"Overall: {total:.1f}% of the lines under src/ that the tests build")
    if args.badge:
        write_badge(args.badge, total)
    for problem in problems:
        print(problem)
    if problems:
        print("Coverage: FAILED")
        return 1
    print("Coverage floors: OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
