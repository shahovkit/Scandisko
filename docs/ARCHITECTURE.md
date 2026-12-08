# Scandisko Architecture

_The layer diagram, the rules and the how-tos arrive with Phase 9 of
`docs/refactor-plan.md`. Until then this file holds what was carried over from the
performance investigations of 2026-12-01 and 2026-12-04 (since deleted; git history keeps
them)._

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

An expanded group's threshold is 0 (`SunburstWidget::addChildren`), so every entry becomes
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
- **Linux:** the backend (`scan_backend_generic.cpp`) was neither compiled nor measured
  after the parallel rewrite, and it counts a hard-linked file once per link.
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
