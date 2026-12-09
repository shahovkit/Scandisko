#!/usr/bin/env python3
"""Structure checks for Scandisko's sources. Python standard library only.

Every build runs it first (CMake target `check-structure`), and ctest runs it
as the test `check_structure`. It prints `file:line: rule: message` for each
broken rule and fails:

  layers     Project includes are written as paths from src/ ("core/scan_tree.h")
             and name a file that exists. A layer includes only itself and the
             layers below it (LAYERS); inside ui/ a folder includes only itself
             and the folders below it (UI_LEVELS). CMake can't stop an include:
             all libraries share src/ as the include root. This check does.
  cycles     No cycles between files in the include graph.
  layout     src/ holds only the layer folders (and ui/'s known folders);
             snake_case names; `#pragma once` in every header; every
             .h/.cpp/.mm under src/ and tests/ is listed in some CMake file.
  size       No source file over MAX_LINES lines.
  colors     No hex or QColor(r, g, b) literals outside ui/style/, except the
             artwork in COLOR_ALLOWLIST (an entry that no longer fires fails).
  i18n       Every key the code uses is in the table in i18n/strings.cpp, every
             key there is used, each has both languages, and the {placeholders}
             of en and ru match.
  resources  Every file named in a CMake file, a .qrc or a .rc exists, and
             every file in resources/ is named by one of them.
  markers    TEMPORARY, TODO, FIXME and HACK only inside
             `#ifdef SCANDISKO_DEV_TOOLS` blocks.

  python tools/check_structure.py [--source-dir <repo root>]
"""

from __future__ import annotations

import argparse
import re
import sys
from collections import deque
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

MAX_LINES = 500
# Artwork that keeps its own colors (paths from src/). Only ever shrinks.
COLOR_ALLOWLIST = {"ui/chart/disco_ball.h", "ui/chart/disco_ball_mirrors.cpp"}
COLOR_HOME = "ui/style/"
MARKERS_RE = re.compile(r"\b(TEMPORARY|TODO|FIXME|HACK)\b")
TRANSLATIONS = "i18n/strings.cpp"

SOURCE_SUFFIXES = {".h", ".cpp", ".mm"}
SNAKE_RE = re.compile(r"[a-z][a-z0-9_]*")
INCLUDE_RE = re.compile(r'^\s*#\s*include\s*"([^"]+)"')

# A C++ comment (blanked by strip_comments) or a literal (kept as it is).
CPP_TOKEN_RE = re.compile(
    r'//[^\n]*|/\*.*?\*/|R"([^(\s]*)\(.*?\)\1"|"(?:\\.|[^"\\\n])*"|\'(?:\\.[^\'\n]*|[^\'\\\n])\'', re.S)

NUM = r"(?:0[xX][0-9a-fA-F]+|\d+(?:\.\d*)?f?)"
ARGS = rf"\s*{NUM}(?:\s*,\s*{NUM}){{0,3}}\s*"
COLOR_RES = [
    re.compile(r"#(?:[0-9A-Fa-f]{8}|[0-9A-Fa-f]{6}|[0-9A-Fa-f]{3,4})\b"),  # "#1A2B3C" in a stylesheet
    re.compile(rf"\bQColor(?:\s+\w+)?\s*(?:\({ARGS}\)|\{{{ARGS}\}})"),  # QColor(1, 2, 3), QColor c{...}
    re.compile(rf"\b(?:QColor::fromRgb\w*|qRgba?|RGB)\s*\({ARGS}\)"),
]

# Translation keys: the table's entries, and the literals the code passes on.
LIT = r'u"(?:[^"\\]|\\.)*"'
ENTRY_RE = re.compile(rf"\{{\s*((?:{LIT}\s*)+),\s*((?:{LIT}\s*)+),\s*((?:{LIT}\s*)+)\}}")
KEY_ARG_RE = re.compile(r'\bt\(\s*(?:[^;"]*?\?\s*)?u?"([^"]+)"(?:\s*:\s*u?"([^"]+)")?')
KEY_LIKE_RE = re.compile(r'"([a-z][a-z0-9_]*(?:\.[a-z0-9_]+)+)"')
PLACEHOLDER_RE = re.compile(r"\{(\w+)\}")

# A file named in a CMake file: an optional leading ${VAR}, then a path.
CMAKE_FILE_RE = re.compile(
    r"(?:(\$\{(\w+)\})|(?<![\w./*$}-]))([\w./-]*)\.(h|cpp|mm|rc|qrc|icns|ico|png|mp3|json|py|cfg|txt|desktop)(?!\w|\.\w)")
CMAKE_SET_RE = re.compile(r'\bset\(\s*(\w+)\s+"?([^\s")]+)"?\s*\)')
# tests/CMakeLists.txt: scandisko_add_test(<name> ...) builds tests/<name>.cpp.
CMAKE_TEST_RE = re.compile(r"\bscandisko_add_test\(\s*(\w+)")


class Checker:
    def __init__(self, root: Path) -> None:
        self.root = root
        self.src = root / "src"
        self.problems: list[str] = []
        self._texts: dict[Path, str] = {}

    # -- helpers ---------------------------------------------------------

    def report(self, path: Path, line: int, rule: str, message: str) -> None:
        self.problems.append(f"{path.relative_to(self.root).as_posix()}:{line}: {rule}: {message}")

    def text(self, path: Path) -> str:
        if path not in self._texts:
            self._texts[path] = path.read_text(encoding="utf-8")
        return self._texts[path]

    def code(self, path: Path) -> str:
        """The file with its comments blanked out; lines stay where they are."""
        def blank(match: re.Match[str]) -> str:
            token = match.group(0)
            return re.sub(r"[^\n]", " ", token) if token.startswith("/") else token
        return CPP_TOKEN_RE.sub(blank, self.text(path))

    def sources(self, folder: Path) -> list[Path]:
        return sorted(p for p in folder.rglob("*") if p.suffix in SOURCE_SUFFIXES)

    def rel(self, path: Path) -> str:
        """Path from src/: 'ui/pages/scan_page.h'."""
        return path.relative_to(self.src).as_posix()

    @staticmethod
    def line_of(text: str, offset: int) -> int:
        return text.count("\n", 0, offset) + 1

    # -- layers and cycles ---------------------------------------------

    def check_include(self, rel: str, target: str) -> str | None:
        """The problem with `rel` including `target`, or None."""
        if not (self.src / target).is_file():
            return f'"{target}" is not a file under src/ (write includes as paths from src/)'
        layer, target_layer = rel.split("/")[0], target.split("/")[0]
        if target_layer != layer and target_layer not in LAYERS[layer]:
            allowed = ", ".join(sorted(LAYERS[layer])) or "no other layer"
            return f"{layer}/ may not include {target_layer}/ (it may use: {allowed})"
        if layer == "ui" and target_layer == "ui":
            own, other = ui_folder(rel), ui_folder(target)
            if other != own and UI_LEVELS[other] >= UI_LEVELS[own]:
                return (f"ui/{own} may not include ui/{other}/: inside ui/, folders build on "
                        "style/ and layout_metrics.h, then controls/ and chart/, then pages/ and dialogs/")
        return None

    def check_layers(self, files: list[Path]) -> dict[str, dict[str, int]]:
        """Checks every include; returns the include graph (file -> target -> line)."""
        graph: dict[str, dict[str, int]] = {}
        for path in files:
            rel = self.rel(path)
            graph[rel] = {}
            for number, line in enumerate(self.text(path).splitlines(), start=1):
                match = INCLUDE_RE.match(line)
                if not match:
                    continue
                problem = self.check_include(rel, match.group(1))
                if problem:
                    self.report(path, number, "layers", problem)
                elif match.group(1) != rel:
                    graph[rel].setdefault(match.group(1), number)
                else:
                    self.report(path, number, "cycles", "includes itself")
        return graph

    def check_cycles(self, graph: dict[str, dict[str, int]]) -> None:
        for component in strongly_connected(graph):
            if len(component) < 2:
                continue
            start = min(component)
            cycle = shortest_cycle(graph, start, component)
            chain = " -> ".join([*cycle, start])
            self.report(self.src / start, graph[start][cycle[1]], "cycles", f"include cycle: {chain}")

    # -- layout and size -------------------------------------------------

    def check_layout(self, listed: set[Path]) -> list[Path]:
        """Checks src/ and tests/; returns the layered sources of src/."""
        layered: list[Path] = []
        for path in sorted(p for p in self.src.rglob("*") if p.is_file()):
            rel = self.rel(path)
            parts = rel.split("/")
            if path.name == "CMakeLists.txt" and len(parts) == 2 and parts[0] in LAYERS:
                continue
            if path.suffix not in SOURCE_SUFFIXES:
                self.report(path, 1, "layout", "only C++ sources and the layers' CMakeLists.txt belong in src/")
            elif len(parts) < 2 or parts[0] not in LAYERS:
                self.report(path, 1, "layout", f"not in a layer folder ({', '.join(LAYERS)})")
            elif parts[0] == "ui" and ui_folder(rel) not in UI_LEVELS:
                known = ", ".join(k for k in UI_LEVELS if k)
                self.report(path, 1, "layout", f"unknown ui/ folder (known: {known})")
            else:
                layered.append(path)
        for path in [*layered, *self.sources(self.root / "tests")]:
            self.check_source_file(path, listed)
        return layered

    def check_source_file(self, path: Path, listed: set[Path]) -> None:
        names = path.relative_to(self.root).parts[1:]
        if not all(SNAKE_RE.fullmatch(name) for name in [*names[:-1], path.stem]):
            self.report(path, 1, "layout", "file and folder names are snake_case")
        if path.suffix == ".h" and not re.search(r"^#pragma once\b", self.text(path), re.M):
            self.report(path, 1, "layout", "header without #pragma once")
        if path not in listed:
            self.report(path, 1, "layout", "not listed in any CMakeLists.txt")
        lines = len(self.text(path).splitlines())
        if lines > MAX_LINES:
            self.report(path, MAX_LINES + 1, "size", f"{lines} lines; split the file (limit {MAX_LINES})")

    # -- colors and markers ----------------------------------------------

    def check_colors(self, files: list[Path]) -> None:
        unused = set(COLOR_ALLOWLIST)
        for path in files:
            rel = self.rel(path)
            if rel.startswith(COLOR_HOME):
                continue
            for number, line in enumerate(self.code(path).splitlines(), start=1):
                if re.match(r"\s*#", line):
                    continue
                for pattern in COLOR_RES:
                    match = pattern.search(line)
                    if not match:
                        continue
                    if rel in COLOR_ALLOWLIST:
                        unused.discard(rel)
                        break
                    self.report(path, number, "colors",
                                f"color literal {match.group(0).strip()!r}: name it in {COLOR_HOME}theme.h")
                    break
        for rel in sorted(unused):
            self.report(self.root / "tools" / "check_structure.py", 1, "colors", f"COLOR_ALLOWLIST: src/{rel} has no color literal left")

    def check_markers(self, files: list[Path]) -> None:
        for path in files:
            dev_lines = dev_tools_lines(self.text(path).splitlines())
            for number, line in enumerate(self.text(path).splitlines(), start=1):
                match = MARKERS_RE.search(line)
                if match and (path.suffix not in SOURCE_SUFFIXES or number not in dev_lines):
                    self.report(path, number, "markers",
                                f"{match.group(1)} outside an #ifdef SCANDISKO_DEV_TOOLS block")

    # -- i18n ------------------------------------------------------------

    def check_i18n(self, files: list[Path]) -> None:
        table = self.src / TRANSLATIONS
        text = self.code(table)
        defined: dict[str, int] = {}
        for match in ENTRY_RE.finditer(text):
            key, en, ru = (join_literals(match.group(i)) for i in (1, 2, 3))
            number = self.line_of(text, match.start())
            if key in defined:
                self.report(table, number, "i18n", f'"{key}" is defined twice (first on line {defined[key]})')
            defined.setdefault(key, number)
            if not en or not ru:
                self.report(table, number, "i18n", f'"{key}" has no {"en" if not en else "ru"} text')
            en_params, ru_params = set(PLACEHOLDER_RE.findall(en)), set(PLACEHOLDER_RE.findall(ru))
            if en_params != ru_params:
                self.report(table, number, "i18n", f'"{key}": en has {{{", ".join(sorted(en_params))}}}, '
                                                   f'ru has {{{", ".join(sorted(ru_params))}}}')
        if not defined:
            self.report(table, 1, "i18n", "no translation table found")
            return
        namespaces = {key.split(".")[0] for key in defined}
        # A key is used where it is passed to t(), or where a literal in a
        # key's namespace ("legend.video") is kept to pass on later.
        used: set[str] = set()
        for path in files:
            if self.rel(path) == TRANSLATIONS:
                continue
            code = self.code(path)
            uses = {(key, self.line_of(code, match.start()))
                    for match in KEY_ARG_RE.finditer(code) for key in match.groups() if key}
            uses |= {(match.group(1), self.line_of(code, match.start()))
                     for match in KEY_LIKE_RE.finditer(code) if match.group(1).split(".")[0] in namespaces}
            for key, number in sorted(uses, key=lambda use: use[1]):
                used.add(key)
                if key not in defined:
                    self.report(path, number, "i18n", f'"{key}" is not defined in src/{TRANSLATIONS}')
        for key in sorted(defined.keys() - used):
            self.report(table, defined[key], "i18n", f'"{key}" is never used')

    # -- resources and CMake listings --------------------------------------

    def cmake_files(self) -> list[Path]:
        return [self.root / "CMakeLists.txt", *sorted((self.root / "cmake").glob("*.cmake")),
                *sorted(self.src.glob("*/CMakeLists.txt")), self.root / "tests" / "CMakeLists.txt"]

    def named_files(self) -> set[Path]:
        """Every file a CMake file, a .qrc or a .rc names; reports the missing ones."""
        named: set[Path] = set()
        variables = {"PROJECT_SOURCE_DIR": self.root, "CMAKE_SOURCE_DIR": self.root}

        def name(path: Path, number: int, target: Path, what: str) -> None:
            target = target.resolve()
            named.add(target)
            if not target.is_file():
                self.report(path, number, "resources", f"{what} {target.relative_to(self.root).as_posix()!r} "
                                                       "does not exist")

        for path in self.cmake_files():
            in_module = path.parent.name == "cmake"
            here = {"CMAKE_CURRENT_SOURCE_DIR": self.root if in_module else path.parent,
                    "CMAKE_CURRENT_LIST_DIR": path.parent}
            for number, line in enumerate(self.text(path).splitlines(), start=1):
                line = strip_cmake_comment(line)
                setting = CMAKE_SET_RE.search(line)
                if setting:
                    value = resolve_cmake(setting.group(2), {**variables, **here})
                    if value is not None:
                        variables[setting.group(1)] = value
                for match in CMAKE_TEST_RE.finditer(line):
                    name(path, number, path.parent / f"{match.group(1)}.cpp", "test source")
                for match in CMAKE_FILE_RE.finditer(line):
                    base = {**variables, **here}.get(match.group(2)) if match.group(1) else here[
                        "CMAKE_CURRENT_SOURCE_DIR"]
                    rest = f"{match.group(3)}.{match.group(4)}".lstrip("/")
                    if base is not None and rest != f".{match.group(4)}":
                        name(path, number, base / rest, "file")

        resources = self.root / "resources"
        for qrc in sorted(resources.glob("*.qrc")):
            for match in re.finditer(r"<file\b[^>]*>([^<]+)</file>", self.text(qrc)):
                name(qrc, self.line_of(self.text(qrc), match.start()), qrc.parent / match.group(1).strip(),
                     "resource")
        for rc in sorted(resources.glob("*.rc")):
            for match in re.finditer(r'"([^"]+\.\w+)"', self.text(rc)):
                name(rc, self.line_of(self.text(rc), match.start()), rc.parent / match.group(1), "resource")

        for path in sorted(p for p in resources.rglob("*") if p.is_file()):
            if path.resolve() not in named:
                self.report(path, 1, "resources", "not used by any CMake file, .qrc or .rc: delete it")
        return named

    # -- all -------------------------------------------------------------

    def run(self) -> list[str]:
        listed = self.named_files()
        layered = self.check_layout(listed)
        self.check_cycles(self.check_layers(layered))
        self.check_colors(layered)
        self.check_i18n(layered)
        self.check_markers([*layered, *self.sources(self.root / "tests"), *self.cmake_files()])
        return self.problems


def ui_folder(rel: str) -> str:
    """'ui/pages/scan_page.h' -> 'pages'; 'ui/layout_metrics.h' -> ''."""
    parts = rel.split("/")
    return parts[1] if len(parts) > 2 else ""


def join_literals(group: str) -> str:
    """u"ab" u"cd" -> abcd."""
    return "".join(re.findall(r'u"((?:[^"\\]|\\.)*)"', group))


def strip_cmake_comment(line: str) -> str:
    quoted = False
    for i, char in enumerate(line):
        if char == '"' and (i == 0 or line[i - 1] != "\\"):
            quoted = not quoted
        elif char == "#" and not quoted:
            return line[:i]
    return line


def resolve_cmake(value: str, variables: dict[str, Path]) -> Path | None:
    """'${PROJECT_SOURCE_DIR}/resources' -> the path; None for what it can't resolve."""
    match = re.fullmatch(r"\$\{(\w+)\}(/[\w./-]*)?", value)
    if not match or match.group(1) not in variables:
        return None
    return variables[match.group(1)] / (match.group(2) or "/").lstrip("/")


def dev_tools_lines(lines: list[str]) -> set[int]:
    """The line numbers inside `#ifdef SCANDISKO_DEV_TOOLS` (or its #ifndef's #else)."""
    stack: list[tuple[bool, bool]] = []  # (this branch is dev-only, the #else branch is)
    inside: set[int] = set()
    for number, line in enumerate(lines, start=1):
        match = re.match(r"\s*#\s*(ifdef|ifndef|if|elif|else|endif)\b(.*)", line)
        if not match:
            if any(dev for dev, _ in stack):
                inside.add(number)
            continue
        keyword, argument = match.group(1), match.group(2)
        names_dev = re.fullmatch(r"\s*(defined\s*\(?\s*)?SCANDISKO_DEV_TOOLS\s*\)?\s*", argument) is not None
        if keyword in ("ifdef", "if"):
            stack.append((names_dev, False))
        elif keyword == "ifndef":
            stack.append((False, names_dev))
        elif keyword in ("elif", "else") and stack:
            stack[-1] = (keyword == "else" and stack[-1][1], False)
        elif keyword == "endif" and stack:
            stack.pop()
    return inside


def strongly_connected(graph: dict[str, dict[str, int]]) -> list[set[str]]:
    """Tarjan's strongly connected components."""
    index: dict[str, int] = {}
    low: dict[str, int] = {}
    stack: list[str] = []
    on_stack: set[str] = set()
    components: list[set[str]] = []

    def visit(node: str) -> None:
        index[node] = low[node] = len(index)
        stack.append(node)
        on_stack.add(node)
        for target in graph.get(node, {}):
            if target not in index:
                visit(target)
                low[node] = min(low[node], low[target])
            elif target in on_stack:
                low[node] = min(low[node], index[target])
        if low[node] == index[node]:
            component: set[str] = set()
            while True:
                member = stack.pop()
                on_stack.discard(member)
                component.add(member)
                if member == node:
                    break
            components.append(component)

    sys.setrecursionlimit(max(sys.getrecursionlimit(), 4 * len(graph) + 100))
    for node in sorted(graph):
        if node not in index:
            visit(node)
    return components


def shortest_cycle(graph: dict[str, dict[str, int]], start: str, component: set[str]) -> list[str]:
    """[start, a, b, ...]: the shortest include path from start back to start."""
    previous: dict[str, str] = {}
    queue = deque([start])
    while queue:
        node = queue.popleft()
        for target in sorted(graph.get(node, {})):
            if target == start:
                path = [node]
                while path[-1] != start:
                    path.append(previous[path[-1]])
                return path[::-1]
            if target in component and target not in previous:
                previous[target] = node
                queue.append(target)
    return [start]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--source-dir", type=Path, default=Path(__file__).resolve().parent.parent,
                        help="the repository root (default: this script's ../)")
    args = parser.parse_args()
    problems = Checker(args.source_dir.resolve()).run()
    for problem in problems:
        print(problem)
    if problems:
        print(f"check_structure: {len(problems)} problem(s); the rules are in tools/check_structure.py")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
