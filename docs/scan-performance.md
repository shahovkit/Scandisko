# Scan Performance Investigation

_Date: 2026-12-01_

Can the filesystem scan be made faster, including by running it in parallel? **Yes.** Measurements show about a **7x speedup** for a full C: scan is achievable: from 14.4 s down to about 2 s.

## Implementation status

Steps 1 and 2 are implemented (sections 1 and 2 and the `childCount` fix below). Measured on the same C: drive with files cached:

| Engine | Time on C: |
|---|---|
| Before | 14.5 s |
| After | 1.9–2.0 s (**about 7.4x faster**) |

- **Same results:** both engines found the same files, folders, inaccessible folders and byte totals, and the same size for every top-level folder.
- **Cancel:** stops within 3–7 ms.
- **`childCount` bug confirmed:** C: has a folder with 69,839 entries, which the old 16-bit `childCount` stored incorrectly. The old engine reported 18,566 as the largest child count, the new one 69,839.
- **Not yet tested:** a spinning hard drive (no HDD available). The Linux backend compiles. macOS was measured later; see "macOS" below.

Step 3 is also implemented (section 3), together with a switch to **space on disk**:

| Engine | Time on C: (3–4 alternating runs) |
|---|---|
| After steps 1–2 | 1.95–2.33 s |
| After step 3 | 1.60–1.79 s (**about 17% faster**) |

- **Windows:** `GetFileInformationByHandleEx(FileFullDirectoryInfo)` with a 256 KB buffer per worker thread, falling back to 64 KB if a server rejects the large buffer. Paths get the `\\?\` prefix, so folders past the 260-character `MAX_PATH` limit are now listed: on C: this made 9 more folders readable (166 → 157 inaccessible) and found about 100 more files.
- **macOS:** asks `getattrlistbulk` for `ATTR_FILE_TOTALSIZE` as well, and keeps its buffer off the thread stack.
- **Linux:** `readdir` plus `fstatat` relative to the open directory, replacing `QDir`/`QFileInfo` (not compiled or measured here).
- **Paths and names:** listings return UTF-8 names in one packed buffer; full paths are built only for subfolders and top-file candidates.
- **Sizes:** the chart, progress and `[Inaccessible]` now use space on disk (`AllocationSize`, `ATTR_FILE_ALLOCSIZE`, `st_blocks`). The logical size is kept in `ScanTree::logicalSize()` and shown in the hover tooltip when it differs at the displayed precision. On Windows the listing's `AllocationSize` is wrong for files compressed by Windows; see the next section.
- **Hard links:** counted once on Windows (see below) and macOS; Linux still counts them once per link.

### Files compressed by Windows (WOF) report 0 bytes on disk

Windows can compress files with **WOF** (Windows Overlay Filter), the mechanism behind CompactOS and `compact /exe`. WOF stores the compressed data in a hidden stream and leaves the file's main stream empty. The directory listing (`FileFullDirectoryInfo`) reports only the main stream, so it gives **0 bytes on disk** for these files. Only an opened file reports the real figure (`FileStandardInfo`), because the WOF filter corrects it there. WOF also hides its reparse point from listings: these files have no compressed, sparse or reparse-point attribute and look like plain files.

Found on `C:\Windows\assembly` (the .NET native images), which Scandisko showed as 3.37 GB with 563 MB on disk:

| Method | On disk |
|---|---|
| Directory listing (before the fix) | 563 MB |
| Opening each file | 1,915 MB |
| `compact /s /q` (Windows' own tool) | 2,006,413,750 bytes ≈ 1,913 MB |

The listing and the opened files disagreed on exactly 777 files, the same number `compact` reports as compressed.

**Fix (`scan_backend_win.cpp`, `listingAllocationUnreliable`):** a file whose listing says 0 bytes on disk although it has data is opened for attributes only, and its space on disk is taken from `FileStandardInfo`. Every other file with data has a non-zero `AllocationSize`: at least one cluster, or its size rounded up to 8 bytes when it is stored inside its MFT record. Excluded from the check:

- sparse files, which can really take 0
- cloud placeholders (OneDrive Files On-Demand, attributes `OFFLINE`, `RECALL_ON_OPEN`, `RECALL_ON_DATA_ACCESS`), which really take 0 and may start downloading if opened

Measured on all of C: (1 thread, files cached):

| | Before | After |
|---|---|---|
| Files with data but 0 bytes on disk | 3,731 | 0 |
| Space on disk | 142,762 MB | 146,766 MB (**+4.0 GB**) |
| Listing time | 8.36–8.49 s | 8.64–8.70 s |

The extra time is about 0.07 ms per opened file, spread over the worker threads in a real scan. The affected files were in Edge, EdgeCore and EdgeWebView (1,452 files), `C:\Windows\assembly` (777), Windows Defender (688 in `ProgramData\Microsoft`), `System32\DriverStore` (262) and browser caches under `AppData` (485). On a PC where Windows has turned CompactOS on, most of `C:\Windows` is affected, so the cost and the correction are both larger there; this was not measured.

The fix is Windows only. The same kind of error on macOS (compressed files) or Linux (compressed filesystems such as btrfs) was not checked.

### Hard links were counted once per link on Windows

A hard link is another name for the same file: the data is stored once, and an extra link costs only a directory entry. Windows uses hard links heavily: most files in `System32`, `SysWOW64` and `Microsoft.NET` are links into the component store `WinSxS`, and Edge versions share files the same way. The Windows backend added every name's size, so it counted that data two or more times. Because `[Inaccessible]` is the volume's used space minus what the scan found, the extra was taken out of `[Inaccessible]`.

Checked against a separate reference scanner that opens every file, reads its space on disk from the open file, and counts each file ID once. C: had 449.43 GB capacity and 170.2 GB used; the session was not elevated:

| | Before | After | Reference |
|---|---|---|---|
| Space on disk of the files found | 153.29 GB | 142.40–142.44 GB | 142.40 GB |
| Files | 463,155 | 427,589 | 427,618 |
| `[Inaccessible]` | 16.91 GB | 27.82 GB | — |
| Time on C: | 1.6 s | 1.73–1.87 s | 9.6 s |

The difference before the fix, 10.94 GB, equals the space of the duplicate links the reference scanner found (10.91 GB), plus the disk's own changes between runs. Apart from duplicates, every file's space on disk agreed.

**Fix (`scan_backend_win.cpp`):** on volumes that support hard links (`FILE_SUPPORTS_HARD_LINKS`, checked in `setRoot()`), folders are listed with `FileIdExtdDirectoryInfo` instead of `FileFullDirectoryInfo`. It returns the same fields plus each file's 128-bit ID, so no file has to be opened. A file whose ID was already seen in this scan is left out, as the macOS backend does with (device, inode). The listing doesn't report the number of links, so every file's ID is kept, in a set split into 64 shards with a lock each. If a filesystem or server rejects the ID listing, that folder falls back to `FileFullDirectoryInfo` without deduplication. FAT and exFAT have no hard links and keep the old listing.

**Known limitation: which folder a shared file is shown in varies between scans.** The first name the scan reaches keeps the file and the others are left out, and with folders listed in parallel that order changes between runs. Totals stay the same, but over three scans `WinSxS` showed 2.36–2.43 GB and one EdgeWebView version folder varied by 511 MB. macOS has the same behavior.

### macOS

_Measured 2026-12-02 on an M4 Pro MacBook Pro (14 cores, 48 GB), macOS 26.3.1, APFS. The internal drive holds about 2.8M files and 500k folders (392 GB). CrowdStrike Falcon was running._

| Scan of `/` | Time |
|---|---|
| Before | 36.7–38.0 s |
| After | 13.3–15.7 s (**about 2.6x faster**) |

The background load on the Mac varied between runs, so old and new were run alternately. Both found the same files and bytes; the "after" scan lists 500k folders instead of 832k.

**The Data volume was scanned twice.** On APFS the System volume (`/`) and the Data volume (`/System/Volumes/Data`) form a volume group and report the same `st_dev`, so the backend's device-ID check didn't stop at the Data volume's mount point. Also, `getattrlistbulk` reports a mount point with its parent's device ID, so that check never caught any mount point. Scanning `/` reached the Data volume through the firmlinks (`/Users`, `/Applications`, `/Library`, `/private`, ...) and again through `/System/Volumes/Data`. Hard-link dedup hid the duplicate files, but every folder of the Data volume was listed twice, and whether a file appeared under `/Users/...` or `/System/Volumes/Data/Users/...` depended on which listing got there first.

**Fix (`scan_backend_mac.cpp`):** the listing also asks for `ATTR_DIR_MOUNTSTATUS`, and folders with `DIR_MNTSTATUS_MNTPOINT` are skipped. This also stops the scan at `/dev`, `/System/Volumes/Preboot`, `VM`, `Update` and the like, which were opened before but contributed nothing. Firmlinks aren't mount points, so `/Users` and the rest are still scanned. A few folders exist only at the Data volume's root (`.Spotlight-V100`, `.fseventsd`, `.DocumentRevisions-V100`, `MobileSoftwareUpdate`); scanning `/` no longer reaches them, so their space is part of `[Inaccessible]`. Most of them were unreadable anyway.

**Threads: 8 instead of 32.** APFS serializes the metadata reads a listing waits on, so more threads only add contention:

| Threads | `/` (default settings, busy Mac) | Data volume only (raw listing, quiet Mac) |
|---|---|---|
| 4 | 17.1–17.6 s | — |
| 6 | 13.6–13.9 s | — |
| 8 | 13.5–14.0 s | 13.2 s |
| 10 | 14.8–18.3 s | — |
| 14 / 16 | 17.3–17.7 s | 15.0 s |
| 32 | 21.8 s | 15.4 s |
| 64 / 128 | — | 15.6–16.3 s |

**Hard links:** the listing now also returns each entry's link count, and only entries with more than one link go through the shared dedup set. Before, every file took the set's lock and the set grew to about 2.8M entries; now ordinary files never touch it. Folders with more than one link (HFS+ directory hard links, used by Time Machine on HFS+ disks) are deduplicated too, so each is listed once. APFS clones have their own file IDs and are still counted at full size each; the old comment claiming they were counted once was wrong.

**What limits the speed now: reading metadata from the SSD.** During a full scan the SSD serves 35,000–50,000 random 4 KB reads per second, even on repeated scans: APFS doesn't keep the metadata of a whole 3M-entry volume cached. Smaller folders do stay cached (`/Applications` took 2.1 s the first time, then 0.6 s). Per entry, listing a cached folder costs 0.65–0.76 µs; requesting fewer attributes makes no measurable difference, because APFS reads each entry's inode record either way. The engine adds about 5% on top of the raw listing.

**Do not use `searchfs()`.** APFS reports `VOL_CAP_INT_SEARCHFS`, and a catalog search would avoid opening folders, much like reading the MFT on Windows. Running one over `/System/Volumes/Data` panicked the kernel ("Taking non-sleepable RW lock with preemption enabled", in `com.apple.filesystems.apfs`) and restarted the Mac.

## Choosing the number of threads

The thread count is chosen from the **type of storage** being scanned, detected when the scan starts (`ScanBackend::storageKind()`). It is not based on the core count.

| Detected storage | Threads | How it is detected |
|---|---|---|
| SSD / NVMe | 32 (8 on macOS) | Windows: the drive reports no seek penalty. Linux: `rotational` = 0. macOS: volumes of the boot disk. |
| Network share | 64 | Windows: UNC path or mapped drive. Linux: nfs/cifs/sshfs and similar. macOS: not a local mount. |
| Spinning hard drive | 1 | Windows: the drive reports a seek penalty. Linux: `rotational` = 1. |
| Unknown | 8 | Detection failed, for example behind a USB bridge or under `/Volumes/` on macOS. |

To force a specific count for testing, set the environment variable `SCANDISKO_SCAN_THREADS=N`. To log the detected storage type and chosen count, set `QT_LOGGING_RULES=scandisko.scan.debug=true`.

### Why storage type and not cores

Listing time (ms) for different thread counts, with files cached:

| Threads | C:, 16 cores | C:, 4 cores | `Program Files`, 2 cores | SMB share, 16 cores |
|---|---|---|---|---|
| 1 | 8,740 | 8,624 | 162 | 1,410 |
| 4 | 2,990 | 2,985 | 86 | 474 |
| 8 | 2,056 | 2,814 | 87 | 317 |
| 16 | 1,883 | 2,850 | 88 | 233 |
| 32 | 1,855 | 2,869 | 90 | 177 |
| 64 | 1,877 | 2,899 | 95 | 168 |

The core counts were simulated by limiting the benchmark to 2 or 4 cores of the 16-core CPU.

- **SSD:** speed stops improving at about one thread per core. From there up to 32 threads it stays within about 4%, whatever the number of cores. Extra threads mostly wait in the kernel, and they help when the folder data isn't cached yet.
- **Network:** each request takes much longer, so speed keeps improving up to 64 threads.
- **Hard drive:** many parallel reads make the read head jump around, so one thread is safest.

### Why not adjust the count while scanning

I also tried a tuner that measured folders listed per second during the scan and doubled the thread count while that kept improving. I removed it because the measurement is too noisy: even with the thread count fixed at 16, the rate per 100 ms window ranged from 52k to 103k folders/s, depending on which part of the disk was being scanned. That variation is larger than the 10–15% effect the tuner had to detect, so two runs on the same disk settled on different counts (8 and 16).

## Test setup

- Drive: C: (NTFS, Samsung 970 EVO NVMe), with 464k files and 151k folders (615k tree nodes) totalling 172 GB
- CPU: 16 hardware threads
- Build: MSVC 2022, Release, Qt 6.11.1
- Cache: warm (files already cached by Windows). The first, uncached run of the current engine took 18.2 s.
- Run as a normal user. 166 folders were inaccessible, the same number in every variant.

## Results

| Variant | Time on C: |
|---|---|
| **The app's `ScanEngine` today** | **14.4 s** |
| `ScanEngine` with an O(1) child append (fix 1 below) | 9.5 s |
| Raw `FindFirstFileExW` listing, 1 thread (the lower limit for today's design) | 8.7 s |
| Raw `GetFileInformationByHandleEx` listing, 1 thread | 8.1 s |
| Raw listing, 2 threads | 4.5–5.0 s |
| Raw listing, 4 threads | 2.7–2.9 s |
| Raw listing, 8 threads | 1.9–2.0 s |
| **Raw listing, 16 threads** | **1.7 s** |
| Raw listing, 32 threads | 1.8–1.9 s (slower than 16) |

Where a cell gives a range, the lower number is `GetFileInformationByHandleEx` and the higher is `FindFirstFileExW`. All variants found the same file count and total bytes.

## 1. The quick win: a quadratic slowdown in `ScanTree::addNode` (about 35% of scan time)

`src/models/scan_tree.cpp` (`addNode`) adds each new child by walking the parent's whole list of children to find the last one:

```cpp
NodeIndex sib = p.firstChild;
while (m_nodes[sib].nextSibling != NoNode)
    sib = m_nodes[sib].nextSibling;
```

For a folder with N entries this is N²/2 steps. Folders such as `C:\Windows\WinSxS` have tens of thousands of entries, so this alone cost about **5 of the 14.4 seconds**.

**Fix:** remember each folder's last child, for example in a side array `QVector<NodeIndex> m_lastChild` so that `Node` stays 32 bytes. With that change the scan took 9.5 s, and the engine's own processing added only about 0.8 s on top of the raw listing time.

## 2. The big win: list folders in parallel (about 5x more)

Listing folders one at a time spends most of its time waiting on one Windows call per folder: about 57 µs each, for 151k folders. Running those calls on several threads scales well up to 8–16 threads and then levels off.

### Suggested design

The tree code stays single-threaded, so it needs no locks:

- **Worker threads** (std::thread or `QThreadPool`, `min(hardware_concurrency, 16)`) take folder paths from a shared queue, call `ScanBackend::listDirectory()`, and pass back `(node index, listing)`.
- **One builder thread** (the existing `ScanEngine::run`) owns the `ScanTree`. It:
  - adds each listing's children in one batch,
  - queues the subfolders together with their new node indexes,
  - keeps track of progress (`itemsProcessed`, `bytesAccounted`, `currentPath`) and the top-20 files, as it does now.
- **Folder sizes are summed in one pass at the end.** A child's index is always higher than its parent's, so walking the nodes from last to first and doing `size[parent] += size[child]` gives correct totals in O(n). This replaces the `Aggregate` stack frames, which assume a fixed processing order.
- **Cancellation:** workers check `m_cancelled` before each folder and exit when it is set.
- **A side benefit:** each folder's children end up next to each other in the node array, which helps memory access.

The builder needs about 0.8 s for C:, which is less than the 1.7 s of parallel listing, so it won't hold things up.

**Expected result: 14.4 s → about 2 s for C: (about 7x).** The gain is probably larger on the first, uncached scan and on network drives, because those wait longer on each call. The uncached case was not measured, because clearing the cache needs admin rights.

### Spinning hard drives

Many parallel reads can make a hard drive slower because the read head jumps around. The app can ask Windows whether a drive has a seek penalty (`IOCTL_STORAGE_QUERY_PROPERTY` with `StorageDeviceSeekPenaltyProperty`) and use fewer threads in that case. This is now implemented; see "Choosing the number of threads".

### macOS and Linux

The same design applies. On macOS, the shared `Impl::seen` set (hard-link dedup) would need a mutex, or the dedup could move into the builder thread. (Done; see "macOS" under "Implementation status".)

## 3. Smaller gains

- **Use `GetFileInformationByHandleEx(FileFullDirectoryInfo)`** with a 256 KB buffer instead of `FindFirstFileExW`: about 7% faster, and file IDs can also be requested if you later want to count hard-linked files only once.
- **Build full paths only when needed.** `scan_backend_win.cpp` builds `entry.fullPath` for every entry, but only folders and top-20 candidates use it. The backend could return only names, with the engine building paths on demand.
- **Avoid converting names twice.** Each name is converted from `wchar_t` to `QString`, then to UTF-8 by `toUtf8()` in `allocNode`.

Together these save a few hundred ms on C:.

## 4. Biggest possible gain, but heavy: reading the NTFS file table directly

This is the WizTree approach: read the drive's master file table (`$MFT`) in one go instead of asking folder by folder. Whole-drive scans take seconds even when nothing is cached. The downsides:

- It needs admin rights.
- It only works on NTFS.
- It means writing a parser for the table's records (`$FILE_NAME`, `$DATA`, attribute lists, and so on).

Consider it only after step 2, as an optional "fast mode".

## A related bug: `childCount` wraps around

`Node::childCount` in `src/models/scan_tree.h` is a 16-bit number, so a folder with more than 65,535 entries makes it wrap around. At exactly 65,536 entries it reads as 0, and `sunburst_widget.cpp` (`childCount(idx) > 0`) then won't draw that folder's contents.

**Fix:** merge `childCount` and `_pad` into one 32-bit `childCount`. The node stays exactly 32 bytes.

## Suggested order of work

1. O(1) child append and the 32-bit `childCount` fix: small and safe, 14.4 s → 9.5 s.
2. Parallel scanner with one builder thread and the hard-drive check: 9.5 s → about 2 s.
3. Optional: switch the listing call to `GetFileInformationByHandleEx` and build paths only when needed.
4. Optional, later: an admin-only fast mode that reads the NTFS file table.
