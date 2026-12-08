# Scandisko

A cross-platform disk-usage scanner built with **Qt 6 / C++17**. It scans a
drive or folder and visualizes where space is used with an interactive
**sunburst chart**: pick a drive (or folder), watch the scan, then drill into
the chart, which is colored by folder and file type. Right-click an item to show
it in Explorer (Finder on macOS), copy its path, or delete it.

Backends are selected per platform at configure time:

| Platform | Scan backend            | Produces                          |
|----------|-------------------------|-----------------------------------|
| macOS    | `scan_backend_mac.cpp`  | Self-contained, signed `.app`     |
| Windows  | `scan_backend_win.cpp`  | `Scandisko.exe` (GUI subsystem)   |
| Other    | `scan_backend_generic.cpp` | Plain executable               |

---

## Requirements

Common to both platforms:

- **CMake** ≥ 3.16
- **Qt 6** with the **Widgets** module — **≥ 6.11 and < 7.0** (any Qt 6.11+ patch
  or minor release; the Qt 7 series is not supported)
- A **C++17** compiler
- **Python** ≥ 3.9 (standard library only): every build first runs
  `tools/check_structure.py`, which checks the layer rules
- **Ninja** *or* the platform's native build tool (Make / MSBuild)

> These versions are enforced in `CMakeLists.txt` and checked at configure time —
> CMake aborts with a clear message if Qt is out of range or CMake is too old.
> The Qt range lives in the `SCANDISKO_QT_MIN_VERSION` / `SCANDISKO_QT_MAX_VERSION`
> variables, so edit those if you need to widen it.

### macOS

- Xcode Command Line Tools — `xcode-select --install`
- Qt 6, easiest via Homebrew:
  ```bash
  brew install qt cmake
  ```
  This installs Qt under `/opt/homebrew/opt/qt` and provides `macdeployqt`.

### Windows

- **Visual Studio 2019/2022** with the *Desktop development with C++* workload
  (provides the MSVC compiler), or the standalone Build Tools.
- **Qt 6** for MSVC, via the [Qt Online Installer](https://www.qt.io/download-open-source)
  (e.g. `C:\Qt\6.11.0\msvc2022_64`). `windeployqt.exe` ships with it.
- CMake (bundled with Visual Studio, or install separately).

---

## Build — macOS

From the project root:

```bash
# 1. Configure (point CMake at Homebrew's Qt)
cmake -S . -B build-mac -DCMAKE_PREFIX_PATH=/opt/homebrew/opt/qt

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
- An app icon is picked up automatically if `resources/Disco.icns` exists.

> **Do not run the `deploy` target twice concurrently** — two `macdeployqt`
> passes on the same bundle corrupt its code signature.

To launch:

```bash
open build-mac/Scandisko.app
```

### Full Disk Access

Without **Full Disk Access**, macOS asks for consent the first time a scan
enters each kind of protected folder (Desktop, Documents, Downloads, Photos,
Music, other apps' data) and silently blocks others (Mail, Safari...). macOS
offers no public way to tell beforehand which folders will ask, so Scandisko
doesn't try to guess. Folders you don't allow count as skipped folders on the
results page, and on a drive their space is part of **Inaccessible**.

The drives page shows a note with an **Open System Settings** button while the
app lacks it: turn Scandisko on under *Privacy & Security → Full Disk Access*
(add it with **+** if it isn't listed).

macOS ties the grant to the app's code signature. An ad-hoc signature changes
with every build, so after rebuilding, remove Scandisko from the list with
**−** and add it again.

---

## Build — Windows

Use a **Developer Command Prompt / PowerShell for VS** (so MSVC is on `PATH`),
or pass the Qt path explicitly. Adjust the Qt path to your installed version.

```powershell
# 1. Configure (point CMake at your Qt MSVC kit)
cmake -S . -B build-win -DCMAKE_PREFIX_PATH="C:\Qt\6.11.0\msvc2022_64"

# 2. Build (Release)
cmake --build build-win --config Release
```

The result is **`build-win\Release\Scandisko.exe`** (built as a GUI app, so no
console window appears).

### Bundling Qt DLLs for distribution

Running the `.exe` outside the Qt environment needs the Qt runtime DLLs beside
it. Use `windeployqt`:

```powershell
C:\Qt\6.11.0\msvc2022_64\bin\windeployqt.exe build-win\Release\Scandisko.exe
```

This copies the required Qt DLLs and plugins next to the executable so it can be
zipped and run on a machine without Qt installed.

---

## Project layout

Each folder under `src/` is a static library (a layer), and may only use the
layers below it; `tools/check_structure.py` enforces this on every build.

```
src/
  app/                     main() and the main window              → ui, state, platform, audio, i18n, core
  ui/                      pages/ (drives, scan, results), chart/ (sunburst,
                           disco ball, legend), controls/, dialogs/,
                           style/ (theme, icons, palette: all colors)
                                                                   → state, platform, audio, i18n, core
  state/                   AppState: drives scans, holds results   → scanner, platform, audio, i18n, core
  scanner/                 Scan engine + per-platform backends     → core
  platform/                System info, file ops, window chrome    → i18n
  audio/                   Scan music and the ray keys             → QtCore only
  i18n/                    UI strings (en, ru)                     → QtCore only
  core/                    Scan tree, file types, formatSize       → QtCore only
resources/                 App icons, scan music and its ray timeline
tests/                     Qt Test suite (ctest)
tools/                     Structure check, clang-tidy runner, pinned tool versions
CMakeLists.txt             Project setup; each src/<layer>/CMakeLists.txt builds its library
```

## Notes

- Build directories (`build/`, `build-mac/`, `build-win/`, …) are git-ignored;
  build out-of-source as shown above.
- If CMake can't find Qt, double-check `CMAKE_PREFIX_PATH` points at the Qt
  kit directory that contains `lib/cmake/Qt6`.
