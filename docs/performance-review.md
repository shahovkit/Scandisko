# Performance Review: Scan, Animation and Results

_Date: 2026-12-04_

How well does Scandisko run during a scan, during the scan animation, and while viewing the results, and what will hurt on weaker PCs? Two problems are serious: **the scan makes the animation stutter on PCs with few cores**, and **expanding "small items" in a big folder freezes the window for seconds**. Viewing finished results is cheap and stays idle, and the scan itself is already fast.

## How this was measured

- A separate benchmark program compiled the app's own source files and drew the widgets offscreen (`QWidget::render` into a `QImage`). Nothing in the repo was changed for it.
- Machine: Intel Core i9-9900, 16 hardware threads, NVMe SSD, Windows 11. Build: MSVC 2022, Release, Qt 6.11.1.
- Chart and dial side: 728 px, the size in the default 760 px wide window. 150% display scaling was simulated with `QT_SCALE_FACTOR=1.5`.
- Scans are of C: with the files already cached by Windows (590,633 items).
- A 2-core PC was simulated by limiting the process to 2 cores (`SetProcessAffinityMask`). The cores keep their full speed, so a real weak PC would be slower still.
- **Weak PC estimate:** a weak laptop CPU is roughly 2.5–3× slower per core than this i9. This is an estimate, not a measurement. 150% display scaling made drawing 1.4–1.5× slower here.

All numbers are from the i9 at 100% scaling unless stated otherwise.

## 1. The scan stutters the animation on PCs with few cores (high)

On an SSD the scan starts 32 listing threads plus the tree-building thread (`ScanEngine::run`), all at the same priority as the thread that draws the window. On a PC with few cores they take the CPU away from the animation.

A real scan of C: ran while the dial drew 24 rays at about 60 fps:

| 2 cores | Scan time | Frame avg | 95% of frames under | Worst frame |
|---|---|---|---|---|
| Dial alone | — | 5.3 ms | 8 ms | 12 ms |
| During scan (as now) | 6.4 s | 21 ms | 61–79 ms | 160–204 ms |
| During scan, drawing thread prioritized | 8.2 s | 7–8 ms | 10–14 ms | 40–65 ms |

The two "during scan" rows were each run twice; the ranges cover both runs. As now, the dial got about 110 frames drawn during the scan; with the drawing thread prioritized, about 460.

With all 16 threads, frames during a scan averaged 14 ms against 6 ms alone (95% under 21 ms), already at the edge of 60 fps.

**Fix:** run the scan threads below normal priority:

- `SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL)` at the top of `ListingPool::workerLoop` (`src/scanner/scan_engine.cpp`), or the equivalent on macOS and Linux.
- `m_scanEngine->start(QThread::LowPriority)` in `AppState::startScan` (`src/state/app_state.cpp`).

The third row of the table tested the equivalent change (raising the drawing thread instead of lowering the scan threads). The cost is a slower scan on a 2-core PC (6.4 → 8.2 s), because the animation now gets its share of the CPU. That is one more reason to make the animation cheaper (section 3).

## 2. Expanding "small items" in a big folder freezes the window (high)

When a "small items" group is expanded, its threshold becomes 0 (`SunburstWidget::addChildren`, `src/charts/sunburst_widget.cpp`), so every entry becomes its own block, most of them far narrower than a pixel.

On C:, the biggest folder (a `C:\Windows\servicing\Sandboxes\...` package with 69,839 entries) becomes 69,840 blocks:

| Biggest folder | Blocks | Build block list | Full redraw | Full redraw, names on |
|---|---|---|---|---|
| Grouped (normal) | 5 | 6 ms | 3.8 ms | 3.8 ms |
| Small items expanded | 69,840 | 29 ms | **1,286 ms** | **1,528 ms** |

On a weak PC the full redraw would take roughly 3–4 s. The cached chart image is thrown away and redrawn in full:

- on **every resize step** while the window is dragged (`SunburstWidget::resizeEvent`),
- when switching between Size and On disk,
- when toggling block names,
- when going up a level (`navigateUp` keeps the expanded groups).

Hovering stays cheap even then (3 ms), and finding the block under the mouse takes 0.07 ms.

**Fix:**

- Cap the block count even when a group is expanded. For example, keep a minimum width of about 1 px at the ring's inner edge, or show the largest ~300 entries and group the rest as "N smaller items".
- Skip drawing blocks narrower than half a pixel.
- While the window is being resized, stretch the old cached image and rebuild it once the resizing pauses (a short single-shot timer).

## 3. Scan animation cost per frame (medium)

The dial (`ScanDial`, `src/widgets/scan_page.cpp`) redraws everything at 60 fps: 120 ticks, the disco ball (about 144 visible tiles, each an antialiased path) and the rays.

| Dial frame | 100% | 150% |
|---|---|---|
| Disco ball only | 1.1 ms | 1.6 ms |
| Ticks + disco ball | 1.3 ms | 2.0 ms |
| No music (random sparkle, up to 14 rays) | 2.6 ms | 3.7 ms |
| 24 rays | 6.4 ms | 10.5 ms |
| 48 rays (the limit) | 10.9 ms | 16.3 ms |

Each ray costs about 0.2 ms at 100% (0.3 ms at 150%): a gradient beam, two glow layers, a gradient block and an outline (`paintBeam`, `paintLitBlock`).

**How many rays the music produces.** Replaying `resources/scan-keys.json` with the default tuning (ray life 100%, 8 voice rays) gives about 6 rays alive on average, 12 at the 90th percentile and a peak of about 17. Rays that carry on to the block behind add a few more, so the peak is around 17–20. That is 3–6 ms per frame on the i9. On a weak laptop at 150% it would be roughly 15–25 ms, below 60 fps.

The labels and stats card drawn over the dial add only 0.5 ms per frame (whole page 6.9 ms against the dial alone at 5.8 ms), so they are not the problem.

**Fixes, cheapest first:**

- Draw the parts that don't move into a cached image once per resize or progress change: the ticks, and the ball's halo and body.
- Drop or simplify the two glow layers per ray (filled copies of the block behind it).
- If the average frame goes over about 12 ms, switch to 30 fps or a lighter ray style.
- Show a still dial when Windows "Animation effects" is off (`SPI_GETCLIENTAREAANIMATION`).
- The long-term fix is drawing on the GPU (`QOpenGLWidget` or `QRhi`).

## 4. Memory (medium on 4–8 GB PCs)

| Scan of C: (590,633 items) | Private memory |
|---|---|
| Peak during the scan | +128 MB |
| Kept afterwards | +76 MB |

**The tree's arrays keep unused room.** `QVector` and `QByteArray` grow by doubling, so after the scan the node array has 1,048,575 slots for 590,633 nodes, and the name buffer is 32 MB. About 30 MB of the 76 MB kept is unused room. A 3M-file drive would carry about 150 MB of it.

- **Fix:** call `squeeze()` on `m_nodes`, `m_names`, `m_logicalSize` and `m_lastChild` when the scan finishes. `m_lastChild` (4 MB for C:) is only needed while the tree is built and for the few later inserts and deletes.

**The hard-link set stores every file.** To count hard links once, the Windows scanner keeps every file's 128-bit ID in a `std::unordered_set` split into 64 shards (`SeenFileIds`, `src/scanner/scan_backend_win.cpp`). The listing doesn't report link counts, so every file goes in.

- Estimate (not measured on its own): about 70–80 bytes per file with the list nodes, allocation overhead and buckets. That is roughly 30 MB for C:'s 427k files and around 200 MB for a 3M-file drive. It is freed when the scan ends, so it shows up in the peak.
- **Fix:** a flat open-addressing hash table of 64-bit IDs (NTFS IDs fit in 64 bits; ReFS needs the full 128) would use 6–8× less. On NTFS, a bitmap indexed by MFT record number would need about 1 bit per file and no locks.

**Done (2026-12-05).** `ScanTree::finishBuilding()` squeezes the arrays and frees `m_lastChild` at the end of the scan. `SeenFileIds` is now a flat open-addressing table (64-bit slots for NTFS IDs, 128-bit for ReFS), about 11–21 bytes per file. Each drive's backend, and with it its ID set, is freed as soon as that drive is listed. Scan of C: (594,948 items), three runs each:

| | Before | After |
|---|---|---|
| Peak during the scan | +146–152 MB | +117–127 MB |
| Kept afterwards | +82 MB | +46–49 MB |
| Scan time | 1.8–2.2 s | 1.7–1.9 s |

File counts and byte totals are unchanged, so hard links are still counted once.

## 5. Music engine starts on every launch, even with music off (low–medium)

`ScanPage` always holds a `ScanMusic` (`src/widgets/scan_page.h`), and music is off by default (`AppState::m_scanMusic = false`, not saved). On every launch it:

- starts Media Foundation and creates the media engine, which preloads the track;
- decodes the whole 4 MB MP3 on a background thread and runs an FFT analysis over it.

| Measured | |
|---|---|
| Constructor on the GUI thread | 21 ms |
| Background CPU until done | 0.9 s (over 1.4 s) |
| Private memory | +46 MB at peak, +11 MB kept |

The result of the analysis, `ScanMusic::hits()`, is never called anywhere.

**Fix:** remove the analysis, and create `ScanMusic` only when the music setting is turned on.

## 6. Small items (low)

- **Timers.** The dial's 16 ms `Qt::PreciseTimer` makes Qt use a Windows multimedia timer, which raises the timer resolution to 1 ms and costs battery on laptops. The progress line (16 ms) and the pulse dot (33 ms) run their own timers, which can add extra repaints each frame. Drive all three from one timer.
- **Unused work during scans.** `ScanEngine::run` builds a top-20 list of the largest files with their full paths and copies it into every progress update (5 per second), but nothing displays `ScanProgress::topFiles`. Remove it.
- **Hover with names on.** The text outlines of the highlighted blocks are rebuilt on every hover change (`paintLabel`), and the centre disc redraws the disco ball each time (`paintCenter`). At the drive root, hovering an outer-ring block takes 3.0 ms without names and 7.0 ms with them. Both could be cached.

**Done (2026-12-05).**

- **Timers.** The progress line and the pulse dot already repainted on the dial's frames. The dial now ticks from `FrameTimer` (`src/platform/frame_timer.cpp`), a high-resolution waitable timer on Windows 10 1803 and later, instead of a `QTimer`. Qt turns every timer of 20 ms or less into a multimedia timer whatever its type, so changing the type would not have helped. With the new timer, `Sleep(1)` in the process still takes about 15 ms, which shows the process no longer asks for 1 ms resolution (1.5 ms with the old timer). Frames stay as even: 95% of gaps between 16.0 and 16.6 ms, against 14.9–17.0 ms before.
- **Unused work.** `ScanProgress::topFiles` and the code that built it are gone.
- **Hover.** Each block name is drawn once into its own image when the chart image is built, and the hover copies the lit blocks' names from those images. The center disc's backdrop with the faint ball is an image too, and only its text is drawn each time. Same test chart (389 outer blocks hovered, 728 px), before → after:

| Hover repaint | Before | After |
|---|---|---|
| Names on, 100% | 4.0 ms (worst 9.3) | 1.0 ms (worst 2.0) |
| Names off, 100% | 2.8 ms (worst 5.0) | 1.0 ms (worst 1.8) |
| Names on, 150% | 10.5 ms (worst 13.7) | 3.9 ms (worst 5.5) |

The renders match the old ones to within 2 of 255 colour levels.

## Fine as is

| Measured | Result |
|---|---|
| Results view, idle | No timers run, so no CPU use |
| Finding the block under the mouse | ~0 ms (0.07 ms with 70k blocks) |
| Hover repaint at the drive root | 3–5 ms |
| Redraw without hover (cached image) | 2.2 ms |
| Full redraw at the drive root, with names | 13 ms |
| Building the block list at the drive root | 0.4 ms (64 blocks) |
| Scan of C: (590,633 items) | 2.1–2.3 s |

The first chart paint in a fresh process took 0.8 s, but that is one-time font loading (the first text draw alone took 319 ms). The real app pays it on the drives page at startup.

## Suggested order of work

1. Scan threads below normal priority (section 1): a few lines, measured to remove the stutter.
2. Cap the block count when small items are expanded, and don't redraw in full on every resize step (section 2).
3. Remove the unused music analysis and create the music engine only when music is on (section 5).
4. `squeeze()` the tree after the scan (section 4).
5. Make the animation cheaper: cached static layer, lighter rays, 30 fps fallback, honour "Animation effects" off (section 3).
6. Optional: a compact file-ID set for hard-link dedup (section 4) and the small items in section 6.
