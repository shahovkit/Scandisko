# Scandisko Architecture

How the code is laid out, the rules that keep it that way, and where new code goes.
Building, testing and the checks are in the [README](../README.md).

## Layers

Each folder under `src/` is a static library, a layer. A layer uses only the layers
below it:

```
app/        main.cpp, MainWindow                                → everything below but scanner
ui/         layout_metrics.h (ChartFrame)                       → state, platform, audio, i18n, core
            pages/    drives, scan, results
            dialogs/  settings
            chart/    sunburst, scan dial and rays, disco ball, legend
            controls/ buttons, bars, drive cards, item menu, caption buttons
            style/    theme, icons, palette (all colors live here)
state/      AppState                                            → core, scanner, platform, audio, i18n
scanner/    ScanEngine, listing pool, tree finalizer,
            one filesystem backend per platform                 → core
platform/   system info, file ops, window chrome, frame timer   → i18n
audio/      ScanMusic, RayKeys                                  → QtCore only
i18n/       Strings (en, ru)                                    → QtCore only
core/       ScanTree, enums, file types, small-item grouping,
            formatSize                                          → QtCore only
```

| Library | Folder | Links |
|---|---|---|
| `Scandisko` (the executable) | `src/app/` | `scandisko_ui`, `_state`, `_platform`, `_i18n`, `_core` |
| `scandisko_ui` | `src/ui/` | `_state`, `_platform`, `_audio`, `_i18n`, `_core`, Qt Widgets |
| `scandisko_state` | `src/state/` | `_scanner`, `_platform`, `_i18n` (private), `_core`, Qt Widgets |
| `scandisko_scanner` | `src/scanner/` | `_core`, Qt Core |
| `scandisko_platform` | `src/platform/` | `_i18n` (private), Qt Widgets |
| `scandisko_audio` | `src/audio/` | Qt Core |
| `scandisko_i18n` | `src/i18n/` | Qt Core |
| `scandisko_core` | `src/core/` | Qt Core |

### Rules

- **Includes are paths from `src/`**: `#include "core/scan_tree.h"`. Every library shares
  `src/` as its include root, so the compiler can't stop a wrong-way include;
  `tools/check_structure.py` does, before anything compiles (the `LAYERS` table at the top
  of the script, kept in step with each layer's `target_link_libraries()`).
- **Inside `ui/`, folders build on each other**: `style/` and `layout_metrics.h`, then
  `controls/` and `chart/`, then `pages/` and `dialogs/`. A folder includes only its own
  files and lower levels (`UI_LEVELS` in the script).
- **`ui/` never includes `scanner/`**: only `state/` starts and cancels scans. The UI asks
  `AppState` and listens to its signals.
- **`core/` has no QtGui or QtWidgets**: no `QColor`, no `QWidget`, no translated text.
  Colors for file types are in `ui/style/palette`; labels come from `i18n/`.
- **All colors live in `ui/style/`** as named `Theme` constants. Stylesheets are built
  from them (`Theme::barStyle()`, `Theme::textStyle()`), never written with hex literals.
  The only exception is the disco ball artwork (`ui/chart/disco_ball.h`,
  `disco_ball_mirrors.cpp`), and that allowlist may only shrink.
- **One main class per `.h`/`.cpp` pair**, file names are the class name in snake_case
  (`ScanEngine` → `scan_engine.h`). Every header starts with `#pragma once`.
- **No file over 500 lines**, and every function within clang-tidy's limits (80 lines,
  cognitive complexity 25). There is no baseline: split the code instead.
- **No `TODO`, `FIXME`, `HACK` or `TEMPORARY`** outside `#ifdef SCANDISKO_DEV_TOOLS`.
  Finish the work, or write down what is open in [Known issues](#known-issues).
- **No cycles** between files in the include graph.

Every build runs the structure check first and stops with `file:line: rule: message`.
The other checks (format, clang-tidy, Cppcheck, tests, coverage floors) run with
`cmake --build <dir> --target check`; see the README.

## Where new code goes

| It is... | It goes in |
|---|---|
| Data about the scanned tree, size math, file classification | `core/` |
| Reading the filesystem during a scan | `scanner/` (shared code) or a backend (OS-specific) |
| Anything else that differs per OS: drives, Trash, Explorer/Finder, window chrome, timers | `platform/` |
| State the pages share, navigation, starting a scan, settings | `state/AppState` |
| User-visible text | `i18n/strings.cpp` (a key per text) |
| A color | `ui/style/theme.h` (a named constant) |
| A widget used by more than one page, or big enough to stand alone | `ui/controls/` |
| Drawing of the sunburst or the scan dial | `ui/chart/` (geometry in `*_layout`/`ring_geometry`, painting in `*_painting`, the widget itself last) |
| A page or a dialog | `ui/pages/`, `ui/dialogs/` |
| Wiring pages together, the main window, command-line arguments | `app/` |

Keep geometry apart from painting, as `sunburst_layout` is: a class without a widget can
be tested. New files in a layer with a coverage floor count toward it (see the README).

A new file has to be listed in its layer's `CMakeLists.txt`; the structure check fails on
an unlisted `.h`/`.cpp`/`.mm` and on a listed file that doesn't exist. A file that builds
on one platform only goes inside that `if(WIN32)` / `elseif(APPLE)` block.

## How to...

### Add or change a translation

All text is in one table at the top of `src/i18n/strings.cpp`, one line per key with both
languages side by side:

```cpp
{u"drives.count", u"{count} drives", u"Дисков: {count}"},
```

1. Add the line. Keys are `area.name` in snake_case (`results.status_items`). Write the
   English and the Russian text; neither may be empty.
2. Use it: `Strings::instance().t("drives.count", {{"count", QString::number(n)}})`.
   Values go in by `{name}` placeholders, never by joining strings, since word order
   differs between languages.
3. Numbers are formatted with `Strings::instance().locale()`, so they read "1,234" in
   English and "1 234" in Russian.

The structure check fails when a key the code uses isn't in the table, when a key in the
table is never used, or when the `{placeholders}` of `en` and `ru` differ. A key counts as
used where it is passed to `t()`, or where a literal in a key's namespace
(`"legend.video"`) is kept to pass to `t()` later. Comments don't count.

A new language is a new column in `Translation` and `initTranslations()`, a case in
`Strings::locale()`, and a radio button in the Settings dialog. `tst_strings` checks every
table it finds; the structure check's i18n rule knows `en` and `ru` only, so extend its
`ENTRY_RE` too.

### Add a resource

1. Put the file in `resources/`.
2. Name it in `resources/resources.qrc` (it is then `":/<name>"` in code) or, for the
   Windows icon, in `resources/app.rc`; the macOS bundle icon is named in
   `src/app/CMakeLists.txt`.

The structure check fails on a file in `resources/` that nothing names, and on a name
that points at no file. Only add what the shipped app loads: design sources, mockups and
alternatives stay out of the repository.

### Add a platform backend

Three places differ per OS, each selected in its own layer's `CMakeLists.txt`:

- **Scanner**: `scanner/scan_backend.h` is the interface. Exactly one of
  `scan_backend_win.cpp`, `scan_backend_mac.cpp` or `scan_backend_generic.cpp` (Linux and
  the rest) is compiled, and it defines `ScanBackend::Impl` and the methods. A new
  backend implements every method of the header: `normalizeRoot`, `isDriveRoot`,
  `queryDiskSpace`, `storageKind` (decides the thread count, see
  [Scanner threads](#scanner-threads)), `setRoot`, `listDirectory` (called from several
  threads at once) and `prefetch` (may return null). Skip symlinks, `.`/`..` and other
  mounts in `listDirectory`; drop hard-link duplicates where the filesystem tells them
  apart. Then select it in `src/scanner/CMakeLists.txt` and run `tst_scanner` and
  `tst_tree_finalizer` on that system.
- **Platform services**: `platform/system_info`, `file_ops` and `frame_timer` keep one
  header and choose per OS with `#ifdef Q_OS_WIN` / `Q_OS_MACOS` inside the `.cpp`. Whole
  files for one OS (`win_window.cpp`, `mac_window.mm`) are added to the library only on
  that OS. Callers outside `platform/` never use `#ifdef Q_OS_*` for something
  `platform/` could answer.
- **Audio**: `audio/scan_music.h` has an inline silent stub; `scan_music_win.cpp`
  (Media Foundation) replaces it on Windows. Another OS adds its own `.cpp` the same way.

CI builds Windows, macOS and Linux on every push (`.github/workflows/ci.yml`), which is
where code under another OS's `#ifdef` gets compiled. The release builds
(`.github/workflows/release.yml`) are another configuration of the same code: a static
Qt on Windows, a universal (arm64 and x86_64) binary on macOS, GCC on Ubuntu 24.04 on
Linux. clazy on Linux doesn't see
Windows-only or macOS-only code.

### Add a test

Tests are Qt Test executables in `tests/`, one per class or area, named
`tst_<what>.cpp`. Add `scandisko_add_test(tst_<what> scandisko_<layer>)` to
`tests/CMakeLists.txt`, linking only the layers the test needs. ctest then runs it, and
the coverage step measures it.

## Developer tools (`SCANDISKO_DEV_TOOLS`)

`-DSCANDISKO_DEV_TOOLS=ON` (default `OFF`; `tools/build.ps1 -Variant dev` on Windows)
defines the macro `SCANDISKO_DEV_TOOLS` everywhere. Today it adds one tool:

- **Endless scan**: a Settings checkbox (`settings.endless_scan`) that keeps the scan
  screen and its music running until Cancel, instead of going on to the results. For
  tuning the dial and the rays. It lives in `ScanEngine::setEndless()`, `AppState` and
  the Settings dialog, each inside `#ifdef SCANDISKO_DEV_TOOLS`.

Release and static builds contain no trace of a developer tool: no setting, no string, no
parameter. ctest checks this: `tools/check_dev_tools.py` searches the built executable for
the tool's name ("endless", in UTF-8 and UTF-16) and runs as `dev_tools_absent` in a
normal build and as `dev_tools_present` in a dev build. A new developer tool goes inside
`#ifdef SCANDISKO_DEV_TOOLS` blocks the same way, and its name goes into
`check_dev_tools.py`. Code under construction may carry `TODO` markers there, but nowhere
else.

## Known issues

Measured on an Intel Core i9-9900 (16 threads, NVMe SSD, Windows 11), MSVC 2022 Release,
Qt 6.11.1, unless stated otherwise. A weak laptop CPU is roughly 2.5–3× slower per core
(an estimate), and 150% display scaling makes drawing 1.4–1.5× slower.

### Scan makes the animation stutter on PCs with few cores (high)

The scan starts up to 32 listing threads plus the tree-building thread
(`ScanEngine::run`), all at the same priority as the GUI thread. With the process limited to
2 cores, a scan of C: (590k items) while the dial drew 24 rays:

| 2 cores | Scan time | Frame avg | 95% of frames under | Worst frame |
|---|---|---|---|---|
| Dial alone | — | 5.3 ms | 8 ms | 12 ms |
| During scan (as now) | 6.4 s | 21 ms | 61–79 ms | 160–204 ms |
| During scan, GUI thread prioritized | 8.2 s | 7–8 ms | 10–14 ms | 40–65 ms |

**Fix:** run the scan below normal priority: `SetThreadPriority(GetCurrentThread(),
THREAD_PRIORITY_BELOW_NORMAL)` at the top of the listing workers' loop (or the macOS/Linux
equivalent), and `m_scanEngine->start(QThread::LowPriority)` in `AppState::startScan`. The
cost is a slower scan on a 2-core PC (6.4 → 8.2 s).

### Expanding "small items" in a big folder freezes the window (high)

An expanded group's threshold is 0 (`SunburstLayout::addChildren`), so every entry becomes
its own block, most far narrower than a pixel. C:'s biggest folder (69,839 entries in
`C:\Windows\servicing\Sandboxes\...`) becomes 69,840 blocks: building the list takes 29 ms,
a full redraw 1.3 s (1.5 s with names on), roughly 3–4 s on a weak PC. The cached chart
image is redrawn in full on every resize step (`SunburstWidget::resizeEvent`), on Size/On
disk, on toggling names, and on going up a level (the expanded groups are kept). Hover stays
cheap (3 ms).

**Fix:** cap the block count even when expanded (e.g. a minimum width of about 1 px at the
ring's inner edge, or the largest ~300 entries plus "N smaller items"); skip blocks narrower
than half a pixel; while resizing, stretch the old image and rebuild once resizing pauses.

### Scan animation cost per frame (medium)

The static layers (ticks, the ball's body and rim) and each ray are already cached as
images. Measured before that caching: each ray cost about 0.2 ms (0.3 ms at 150%), and the
music produces about 6 rays on average, peaking around 17–20. Still open:

- fall back to 30 fps or lighter rays when frames average over about 12 ms;
- show a still dial when Windows "Animation effects" is off (`SPI_GETCLIENTAREAANIMATION`);
- long term, draw on the GPU (`QOpenGLWidget` or `QRhi`).

### The music engine starts on every launch, even with music off (low)

`ScanPage` always holds a `ScanMusic`, so every launch starts Media Foundation and creates
the media engine, which preloads the track (21 ms on the GUI thread). Music is off by
default. **Fix:** create `ScanMusic` only when the music setting is turned on.

### Scanner

- **Not tested on a spinning hard drive** (none available). The thread count for one is 1.
- **Linux:** the backend (`scan_backend_generic.cpp`) is built and tested in CI but was
  never measured after the parallel rewrite. It counts a hard-linked file once per link
  and doesn't stop at mount boundaries.
- **Space on disk of compressed files:** Windows files compressed by WOF report 0 bytes on
  disk in a directory listing; the Windows backend opens such files to read the real figure
  (`listingAllocationUnreliable`). The same kind of error on macOS (compressed files) or
  Linux (btrfs and other compressing filesystems) was not checked.
- **Which folder shows a hard-linked file varies between scans:** the first name reached
  keeps the file, and parallel listing changes that order. Totals stay the same, but over
  three scans `WinSxS` showed 2.36–2.43 GB. macOS behaves the same.
- **Do not use `searchfs()` on macOS.** A catalog search over `/System/Volumes/Data`
  panicked the kernel (APFS, "Taking non-sleepable RW lock with preemption enabled").
- **Possible fast mode:** reading the NTFS `$MFT` directly (the WizTree approach) scans a
  whole drive in seconds even uncached, but needs admin rights, works only on NTFS and
  needs a parser for the file records.

## Scanner threads

The number of listing threads follows the type of storage (`ScanBackend::storageKind()`),
not the core count:

| Detected storage | Threads | How it is detected |
|---|---|---|
| SSD / NVMe | 32 (8 on macOS) | Windows: no seek penalty. Linux: `rotational` = 0. macOS: volumes of the boot disk. |
| Network share | 64 | Windows: UNC path or mapped drive. Linux: nfs/cifs/sshfs and similar. macOS: not a local mount. |
| Spinning hard drive | 1 | Windows: seek penalty. Linux: `rotational` = 1. |
| Unknown | 8 | Detection failed (e.g. behind a USB bridge, or under `/Volumes/` on macOS). |

Listing time of C: (ms, files cached; fewer cores simulated with an affinity mask):

| Threads | C:, 16 cores | C:, 4 cores | `Program Files`, 2 cores | SMB share, 16 cores |
|---|---|---|---|---|
| 1 | 8,740 | 8,624 | 162 | 1,410 |
| 8 | 2,056 | 2,814 | 87 | 317 |
| 16 | 1,883 | 2,850 | 88 | 233 |
| 32 | 1,855 | 2,869 | 90 | 177 |
| 64 | 1,877 | 2,899 | 95 | 168 |

On macOS (M4 Pro, APFS, scan of `/`), 8 threads took 13.5–14.0 s, 14–16 threads
17.3–17.7 s and 32 threads 21.8 s: APFS serializes the metadata reads a listing waits on.
Adjusting the count during the scan was tried and dropped: the rate per 100 ms window
swings from 52k to 103k folders/s at a fixed count, more than the 10–15% effect to detect.

To force a count, set `SCANDISKO_SCAN_THREADS=N`. To log the detected storage and the chosen
count, set `QT_LOGGING_RULES=scandisko.scan.debug=true`.
