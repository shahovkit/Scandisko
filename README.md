# Scandisko

[![CI](https://github.com/shahovkit/Scandisko/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/shahovkit/Scandisko/actions/workflows/ci.yml)
[![Coverage](https://img.shields.io/endpoint?url=https%3A%2F%2Fraw.githubusercontent.com%2Fshahovkit%2FScandisko%2Fbadges%2Fcoverage.json)](#tests-and-checks)
[![Release](https://img.shields.io/github/v/release/shahovkit/Scandisko)](https://github.com/shahovkit/Scandisko/releases/latest)
[![License: GPL v3](https://img.shields.io/badge/license-GPL%20v3-blue)](LICENSE)
![Platforms](https://img.shields.io/badge/platforms-Windows%20%7C%20macOS%20%7C%20Linux-informational)

**A simple, lightweight disk space analyzer for Windows, macOS and Linux.** Scan a
drive or a folder and see where the space went on an interactive sunburst chart,
colored by folder and file type. Then clean up exactly what you choose, nothing more.

![Scandisko showing a scanned 1 TB drive as a sunburst chart](docs/images/scan-result.png)

## Download

Get the latest version from **[Releases](https://github.com/shahovkit/Scandisko/releases/latest)**.
Each one is a single file, with nothing to install:

| System | File |
|---|---|
| Windows 10 / 11 (x64) | `Scandisko-<version>-windows-x64.exe`, one program file |
| macOS (Apple Silicon and Intel) | `Scandisko-<version>-macos-universal.dmg` |
| Linux (x86-64) | `Scandisko-<version>-linux-x86_64.AppImage`; Ubuntu 24.04 or a distribution as new |

`SHA256SUMS.txt` lists their checksums. The files are not code-signed yet: Windows
SmartScreen warns on the first start (*More info › Run anyway*), and macOS opens the app
only after *System Settings › Privacy & Security › Open Anyway*.

## Features

- **Scan a drive, several drives at once, or any folder.** Scanning runs in parallel,
  tuned to the storage (SSD, hard drive or network share). On Windows and macOS hard
  links are counted once.
- **Sunburst chart** of four rings, colored by kind: folders, video, images, audio,
  archives, documents, code, programs, databases. Items too small to see are grouped,
  and a click expands the group.
- **Drill in and out** by clicking the chart, the breadcrumbs, Back and Home. Hover an
  item to see its size and its share of the folder.
- **The whole drive at a glance:** free space and space the scan couldn't read appear
  on the chart next to your files.
- **Act on one item at a time** from its right-click menu: show it in Explorer or Finder,
  copy its path, move it to the Recycle Bin or Trash, or delete it permanently.
- **English and Russian**, switchable in Settings.

## Philosophy

Scandisko answers one question, *where did my disk space go?*, and then gets out of
the way.

- **Simple.** One window, three screens: pick a drive, watch the scan, explore the
  chart. No wizards, no ads, no "optimizer" or cleanup suggestions.
- **Lightweight.** A single file of about 18 MB on Windows, 24 MB on macOS and 29 MB on Linux.
  Nothing to install, no services or background processes, no network access, and no
  settings or cache files left behind.
- **Nothing happens on its own.** A scan starts only when you pick what to scan. There
  is no background indexing and no watching of your files.
- **You decide what gets deleted.** Nothing is ever removed automatically or in bulk.
  You right-click one item and choose: move it to the Recycle Bin or Trash, or delete it
  permanently after a confirmation that names the item and its size.
- **Transparent about space.** Sizes are the space files really take on disk, so the
  chart adds up to what your drive reports. Free space is shown, and space the scan
  couldn't read is shown as such, not hidden or guessed.

## Usage

1. Pick a drive (or several), or choose a folder.
2. Watch the scan: items found, space accounted for, speed, and the folder it is in.
3. Explore the chart: click a folder to go into it, hover to see sizes, and click a
   *small items* block to show what it holds.
4. Right-click an item to show it in Explorer or Finder, copy its path, or delete it.

**Windows:** some system folders need administrator rights. Their space counts as
*Inaccessible*, and the results page offers **Restart as administrator** to scan them.

### macOS: Full Disk Access

Without **Full Disk Access**, macOS asks for consent the first time a scan
enters each kind of protected folder (Desktop, Documents, Downloads, Photos,
Music, other apps' data) and silently blocks others (Mail, Safari...). macOS
offers no public way to tell beforehand which folders will ask, so Scandisko
doesn't try to guess. Folders you don't allow count as skipped folders on the
results page, and on a drive their space is part of **Inaccessible**.

The drives page shows a note with an **Open System Settings** button while the
app lacks it: turn Scandisko on under *Privacy & Security → Full Disk Access*
(add it with **+** if it isn't listed).

---

# Building from source

Each platform has its own scan backend, chosen at configure time:

| Platform | Scan backend | Produces |
|---|---|---|
| Windows | `scan_backend_win.cpp` | `Scandisko.exe` (GUI subsystem) |
| macOS | `scan_backend_mac.cpp` | Self-contained, signed `.app` |
| Other | `scan_backend_generic.cpp` | Plain executable |

## Requirements

- **CMake** ≥ 3.22 (3.16 builds the app alone, without the tests)
- **Qt 6** with the **Widgets** module — **≥ 6.11 and < 7.0**. The tests also need
  **Qt Test**; Qt's installers include it, a Qt built with `-no-feature-testlib` doesn't
- A **C++17** compiler: MSVC 2022, Apple Clang, GCC or Clang
- **Python** ≥ 3.9 (standard library only): every build first runs
  `tools/check_structure.py`, which checks the layer rules
- **Ninja** (Visual Studio's command prompt has it) or the platform's native build tool

> These versions are enforced in `CMakeLists.txt` and checked at configure time —
> CMake aborts with a clear message if Qt is out of range or CMake is too old.
> The Qt range lives in the `SCANDISKO_QT_MIN_VERSION` / `SCANDISKO_QT_MAX_VERSION`
> variables, so edit those if you need to widen it.

Qt can come from the [Qt Online Installer](https://www.qt.io/download-open-source),
Homebrew (`brew install qt`), or `tools/install_qt.py`, which downloads just the parts
Scandisko needs (qtbase) from download.qt.io, checks their SHA-1 and prints the
`CMAKE_PREFIX_PATH` to use:

```bash
python tools/install_qt.py --version 6.11.1 --out ~/Qt
```

The code-quality tools (clang-format, clang-tidy, Cppcheck, gcovr) are pinned in
`tools/requirements.txt` and only needed for the checks, not to build the app. See
[Checks](#tests-and-checks).

---

## Build — Windows

Needs Visual Studio 2022 or its Build Tools with the *Desktop development with C++*
workload, and Qt for MSVC (`msvc2022_64`).

`tools/build.ps1` does everything: it finds Visual Studio, sets up its x64 environment,
configures with Ninja and builds. It expects Qt under `C:\Qt\6.11.1`; point it elsewhere
with `-QtRoot` or the `SCANDISKO_QT_ROOT` environment variable (the folder holding
`msvc2022_64`).

```powershell
tools\build.ps1                      # Release build       → build-msvc\Scandisko.exe
tools\build.ps1 -Deploy              # ...and copy the Qt DLLs next to it (windeployqt)
tools\build.ps1 -Check               # Release build, then every check
tools\build.ps1 -Variant static      # one exe, no DLLs    → build-static\Scandisko.exe
tools\build.ps1 -Variant dev         # with the developer tools → build-dev
tools\build.ps1 -Target format       # build one target (here: reformat the sources)
tools\build.ps1 -Clean               # delete the build folder first
```

| Variant | Folder | Qt | What for |
|---|---|---|---|
| `release` (default) | `build-msvc` | `msvc2022_64` | Everyday build and the checks |
| `static` | `build-static` | `msvc2022_64_static` | A single `Scandisko.exe` to share: static Qt and runtime |
| `dev` | `build-dev` | `msvc2022_64` | `SCANDISKO_DEV_TOOLS=ON` (see `docs/ARCHITECTURE.md`) |
| `coverage` | `build-cov` | `msvc2022_64` | Instrumented build for the coverage floors |

The static variant needs a Qt built with `-static -static-runtime`; Qt's installer doesn't
ship one. `tools\build_static_qt.ps1` builds it (15–60 minutes) into
`<QtRoot>\msvc2022_64_static`, from qtbase's source with a pinned SHA-256 and only the
features Scandisko uses. That Qt has no Qt Test, so the static build runs only the
structure and dev-tools checks.

By hand, from a *x64 Native Tools Command Prompt for VS 2022*:

```bat
cmake -G Ninja -S . -B build-msvc -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/Qt/6.11.1/msvc2022_64
cmake --build build-msvc
C:\Qt\6.11.1\msvc2022_64\bin\windeployqt6.exe --release --no-translations build-msvc\Scandisko.exe
```

The result is **`build-msvc\Scandisko.exe`** (a GUI app, so no console window appears).
`windeployqt6` copies the Qt DLLs and plugins next to it, so the folder runs on a machine
without Qt.

---

## Build — macOS

Needs the Xcode Command Line Tools (`xcode-select --install`) and Qt, e.g.
`brew install qt cmake ninja` (Qt lands in `/opt/homebrew/opt/qt`, with `macdeployqt`).

```bash
# 1. Configure (point CMake at Homebrew's Qt)
cmake -G Ninja -S . -B build-mac -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/opt/homebrew/opt/qt

# 2a. Build just the app bundle (links against your local Qt)
cmake --build build-mac --target Scandisko

# 2b. OR build a fully self-contained, signed .app for distribution:
#     bundles the Qt frameworks inside and ad-hoc code-signs it
cmake --build build-mac --target deploy
```

The result is **`build-mac/Scandisko.app`**.

- The `deploy` target runs `macdeployqt`, strips extended attributes, and
  ad-hoc re-signs the bundle so macOS launches it without a "damaged app"
  warning. The app then runs on any Apple-Silicon Mac without Qt installed.
- The signature is **ad-hoc** (local use). Distributing to other machines
  cleanly through Gatekeeper requires a Developer ID certificate + notarization.

> **Do not run the `deploy` target twice concurrently** — two `macdeployqt`
> passes on the same bundle corrupt its code signature.

To launch:

```bash
open build-mac/Scandisko.app
```

### Full Disk Access after rebuilding

[Full Disk Access](#macos-full-disk-access) is tied to the app's code signature. An ad-hoc signature changes
with every build, so after rebuilding, remove Scandisko from the list with
**−** and add it again.

---

## Build — Linux

Needs GCC or Clang, CMake, Ninja, and Qt's build dependencies (on Ubuntu:
`libgl-dev libegl-dev libxkbcommon-dev libfontconfig-dev libfreetype-dev`). Qt from
`tools/install_qt.py` lands in `<out>/6.11.1/gcc_64`.

```bash
cmake -G Ninja -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=$HOME/Qt/6.11.1/gcc_64
cmake --build build
./build/Scandisko
```

The Linux backend is the generic one: it works, but has no hard-link or mount-boundary
handling (see `docs/ARCHITECTURE.md`, Known issues).

---

## Tests and checks

### Tests

The tests are Qt Test programs in `tests/`, registered with ctest. Any build with Qt Test
builds them (turn them off with `-DSCANDISKO_BUILD_TESTS=OFF`):

```bash
cmake --build build-msvc
ctest --test-dir build-msvc --output-on-failure
```

Without a display (CI, SSH), set `QT_QPA_PLATFORM=offscreen`. ctest also runs
`check_structure` (the layer and layout rules) and `dev_tools_absent` (no developer tools
in a normal build).

### Every check at once

```bash
cmake --build build-msvc --target check      # or on Windows: tools\build.ps1 -Check
```

It builds the app and the tests, then runs, failing on the first problem:

| Step | Target | What it checks |
|---|---|---|
| Format | `format-check` | Every source is in the `.clang-format` style (`--target format` fixes it) |
| Structure | `check-structure` | Layers, include cycles, layout, file sizes, colors, i18n keys, resources, `TODO` markers |
| clang-tidy | `tidy` | `.clang-tidy`'s checks on every compiled source; any finding fails |
| Cppcheck | `cppcheck` | Functions the app never calls |
| Tests | — | ctest |
| Coverage | `coverage` | Line coverage per layer against its floor (`tools/check_coverage.py`) |

Each step is a target of its own as well. The coverage step configures an instrumented
build in `<build>/coverage` and runs the tests there (MSVC: Visual Studio's
`Microsoft.CodeCoverage.Console`; GCC and Clang: gcovr). The floors are `core/` and
`i18n/` 95%, the sunburst layout 90%, `state/`, `scanner/` and `platform/file_ops` 80%;
they may only go up. The step also prints the overall figure, every line under `src/` that
the tests build; on `main`, CI puts it on the `badges` branch for the README's coverage
badge.

CI (`.github/workflows/ci.yml`) runs on every push and pull request: Windows runs
`tools/build.ps1 -Check`, Linux builds with GCC and then with clazy, macOS builds; all three
run the tests.

### Releases

`.github/workflows/release.yml` builds the downloadable files:

| File | What it is |
|---|---|
| `Scandisko-<v>-windows-x64.exe` | One exe, no DLLs: static Qt and MSVC runtime |
| `Scandisko-<v>-macos-universal.dmg` | `Scandisko.app` for Apple Silicon and Intel |
| `Scandisko-<v>-linux-x86_64.AppImage` | One file; needs Ubuntu 24.04 or a distribution as new |
| `SHA256SUMS.txt` | Their checksums |

To release, set the version in `project(Scandisko VERSION x.y.z)` in `CMakeLists.txt`,
commit, then tag that commit and push the tag:

```bash
git tag v1.2.0
git push origin v1.2.0
```

The workflow builds the three, starts each for a few seconds to see it runs, and
creates a **draft** release with them and notes generated from the commits since the
previous tag. Check it on GitHub's Releases page and press *Publish*. A tag that doesn't
match the version in `CMakeLists.txt` fails the run.

*Actions › Release › Run workflow*, or a push that changes the packaging, builds the
files without releasing; they are on the run's page for 14 days.

The files are not code-signed. Windows SmartScreen warns on the first start
(*More info › Run anyway*); macOS refuses it until *System Settings › Privacy &
Security › Open Anyway*.

The static Qt takes about an hour on GitHub's machines, so the workflow builds it once
and keeps it as an asset of a draft release tagged `static-qt`, which is never
published. Changing `tools/build_static_qt.ps1` makes the next run build and keep a new
one; old ones can be deleted there.

### The pinned tools

clang-format, clang-tidy, Cppcheck and gcovr are pinned to one version each in
`tools/requirements.txt` and installed from pip into a `.venv` at the repository root:

```bash
python -m venv .venv
.venv/Scripts/pip install -r tools/requirements.txt    # Windows
.venv/bin/pip install -r tools/requirements.txt        # macOS, Linux
```

Then reconfigure. CMake looks in `.venv` first and refuses another version: the targets
of a missing or wrong tool fail with a message saying so. Nothing else from LLVM needs
installing.

### The pre-commit hook

Install once per clone:

```bash
git config core.hooksPath tools/hooks
```

Before each commit, `tools/hooks/pre-commit` checks the staged files (not the working
tree) with the pinned clang-format and `tools/check_structure.py`. It takes a second or
two; the slower checks are left to `check` and CI.

---

## Project layout

Each folder under `src/` is a static library (a layer), and may only use the
layers below it; `tools/check_structure.py` enforces this on every build. The rules,
and where new code goes, are in [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md).

```
src/
  app/                     main() and the main window              → ui, state, platform, i18n, core
  ui/                      pages/ (drives, scan, results), chart/ (sunburst,
                           disco ball, legend), controls/, dialogs/,
                           style/ (theme, icons, palette: all colors)
                                                                   → state, platform, i18n, core
  state/                   AppState: drives scans, holds results   → scanner, platform, i18n, core
  scanner/                 Scan engine + per-platform backends     → core
  platform/                System info, file ops, window chrome    → i18n
  i18n/                    UI strings (en, ru)                     → QtCore only
  core/                    Scan tree, file types, formatSize       → QtCore only
resources/                 App icons; linux/: the
                           menu entry and icon that `cmake --install` puts in place
tests/                     Qt Test suite (ctest)
tools/                     build.ps1, build_static_qt.ps1, the structure, dev-tools and
                           coverage checks, the clang-tidy runner, install_qt.py, the
                           pre-commit hook, pinned tool versions (requirements.txt)
cmake/                     Compiler warnings, the check targets, coverage
docs/ARCHITECTURE.md       Layer rules, where new code goes, how-tos, known issues
.github/workflows/         ci.yml: CI on Windows, macOS and Linux on every push;
                           release.yml: the downloadable builds, released on a v* tag
CMakeLists.txt             Project setup; each src/<layer>/CMakeLists.txt builds its library
```

## Contributing

Bug reports and pull requests are welcome. Before you start, read
[`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md): it has the layer rules and where new
code goes. Install the pre-commit hook (`git config core.hooksPath tools/hooks`) and run
every check before a pull request (`cmake --build <build> --target check`, or
`toolsuild.ps1 -Check` on Windows); CI runs the same checks. The terms for
contributions are in [`NOTICE.md`](NOTICE.md).

## License

Scandisko's source code is licensed under the **GNU General Public License v3.0 only**
([`LICENSE`](LICENSE)). The name *Scandisko* and its logo and icons are **not** covered
by the GPL: you may build and use them yourself and share unmodified copies for free,
but a modified version must have a different name and icon, and publishing in an app
store under the Scandisko name needs permission. The details, the terms for
contributions and the Qt (LGPLv3) notice are in [`NOTICE.md`](NOTICE.md). The app carries
all three texts built in (*Settings › About › Licenses…*); the macOS `.dmg` and the Linux
install (`share/licenses/scandisko`) have them as files too.

## Notes

- Build directories (`build/`, `build-*/`) are git-ignored; build out-of-source as
  shown above.
- If CMake can't find Qt, double-check `CMAKE_PREFIX_PATH` points at the Qt
  kit directory that contains `lib/cmake/Qt6`.
