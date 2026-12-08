#!/usr/bin/env python3
"""Run clang-tidy over the project's own sources in a compilation database.

    run_tidy.py --clang-tidy <exe> --build-dir <dir> --source-dir <dir> [-j N] [--fix] [file ...]

Checks every .cpp/.mm under src/ and tests/ that the build compiles (headers
come along through .clang-tidy's HeaderFilterRegex), in parallel, and prints
each diagnostic once. Exits 1 when clang-tidy reports anything that isn't in
tools/tidy-baseline.txt, or when a baseline entry no longer fires: the
baseline may only shrink.

Stdlib only. (LLVM's run-clang-tidy hangs on Windows; this replaces it.)
"""

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

DIAGNOSTIC = re.compile(
    r"^(?P<file>.+?):(?P<line>\d+):(?P<col>\d+): (?P<kind>warning|error): (?P<message>.*?)"
    r"(?: \[(?P<checks>[^\]]+)\])?$")
FUNCTION = re.compile(r"function '([^']+)'")
NOISE = ("warnings generated.", "warning generated.", "errors generated.", "error generated.")
# The checks a baseline entry may silence.
BASELINE_CHECKS = {"readability-function-size", "readability-function-cognitive-complexity"}


def project_sources(build_dir: Path, source_dir: Path) -> list[Path]:
    with open(build_dir / "compile_commands.json", encoding="utf-8") as f:
        entries = json.load(f)
    roots = [(source_dir / "src").resolve(), (source_dir / "tests").resolve()]
    files = set()
    for entry in entries:
        path = Path(entry["directory"], entry["file"]).resolve()
        if path.suffix in (".cpp", ".mm") and any(root in path.parents for root in roots):
            files.add(path)
    return sorted(files)


def load_baseline(path: Path) -> set[tuple[str, str, str]]:
    """Entries `<file> <function> <check>`, one per line; # starts a comment."""
    entries = set()
    if not path.exists():
        return entries
    for number, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        line = raw.split("#", 1)[0].strip()
        if not line:
            continue
        parts = line.split()
        if len(parts) != 3 or parts[2] not in BASELINE_CHECKS:
            sys.exit(f"{path}:{number}: expected `<file> <function> <check>` with one of "
                     f"{', '.join(sorted(BASELINE_CHECKS))}")
        entries.add((parts[0], parts[1], parts[2]))
    return entries


def run_one(clang_tidy: str, build_dir: Path, path: Path, fix: bool) -> tuple[Path, int, str, float]:
    cmd = [clang_tidy, "-p", str(build_dir), "--quiet", str(path)]
    if fix:
        cmd.insert(1, "--fix")
    start = time.monotonic()
    proc = subprocess.run(cmd, capture_output=True, text=True, encoding="utf-8", errors="replace")
    return path, proc.returncode, proc.stdout + proc.stderr, time.monotonic() - start


def relative(path: str, source_dir: Path) -> str:
    try:
        return Path(path).resolve().relative_to(source_dir).as_posix()
    except ValueError:
        return Path(path).as_posix()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--clang-tidy", required=True)
    parser.add_argument("--build-dir", required=True, type=Path)
    parser.add_argument("--source-dir", required=True, type=Path)
    parser.add_argument("-j", "--jobs", type=int, default=os.cpu_count() or 4)
    parser.add_argument("--fix", action="store_true", help="apply the fixes clang-tidy offers (one job)")
    parser.add_argument("files", nargs="*", help="only files whose path contains one of these")
    args = parser.parse_args()
    # Diagnostics quote source lines, some of them Russian; a Windows console
    # code page can't print every character.
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")

    source_dir = args.source_dir.resolve()
    clang_tidy = shutil.which(args.clang_tidy) or args.clang_tidy
    baseline = load_baseline(source_dir / "tools" / "tidy-baseline.txt")
    files = project_sources(args.build_dir, source_dir)
    if args.files:
        files = [f for f in files if any(part.replace("\\", "/") in f.as_posix() for part in args.files)]
    if not files:
        print("run_tidy: no project sources in the compilation database", file=sys.stderr)
        return 1

    # Fixes in a shared header must not be applied by two processes at once.
    jobs = 1 if args.fix else args.jobs
    seen: set[str] = set()
    used: set[tuple[str, str, str]] = set()
    findings = 0
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        futures = [pool.submit(run_one, clang_tidy, args.build_dir, f, args.fix) for f in files]
        for future in futures:
            path, code, output, seconds = future.result()
            block: list[str] = []
            keep = False
            diagnostics = 0
            for line in output.splitlines():
                m = DIAGNOSTIC.match(line)
                if m:
                    diagnostics += 1
                    # A header's diagnostics show up once per file that includes it.
                    key = os.path.normcase(os.path.normpath(m["file"])) + line[m.end("file"):]
                    keep = key not in seen
                    seen.add(key)
                    check = (m["checks"] or "").split(",")[0]
                    name = FUNCTION.search(m["message"])
                    entry = (relative(m["file"], source_dir), name.group(1) if name else "", check)
                    if entry in baseline:
                        used.add(entry)
                        keep = False
                    elif keep:
                        findings += 1
                elif line.endswith(NOISE) or line.startswith("Suppressed ") or "Processing file" in line:
                    continue
                if keep:
                    block.append(line)
            rel = path.relative_to(source_dir).as_posix()
            # A crash or a bad command line: no diagnostics, but a failure.
            broken = code != 0 and diagnostics == 0
            if broken:
                findings += 1
            print(f"[{seconds:5.1f}s] {rel}{'  FAILED' if block or broken else ''}", flush=True)
            if block:
                print("\n".join(block), flush=True)
            elif broken:
                print(output, flush=True)

    # Entries for files this run covered that no longer fire.
    covered = {f.relative_to(source_dir).as_posix() for f in files}
    stale = sorted(e for e in baseline - used if e[0] in covered)
    for entry in stale:
        print(f"tools/tidy-baseline.txt: '{' '.join(entry)}' passes now; remove it from the list")
    if findings or stale:
        print(f"run_tidy: {findings} finding(s), {len(stale)} stale baseline entr{'y' if len(stale) == 1 else 'ies'}")
        return 1
    print(f"run_tidy: {len(files)} files clean ({len(used)} baseline entries still needed)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
