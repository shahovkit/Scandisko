#include "scanner/scan_engine.h"
#include "core/app_types.h"
#include "core/scan_progress.h"
#include "core/scan_tree.h"
#include "scanner/listing_pool.h"
#include "scanner/scan_backend.h"
#include "scanner/tree_finalizer.h"
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QLoggingCategory>
#include <algorithm>
#include <cstddef>
#include <exception>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

// Scan diagnostics (worker count, timing). Off by default; enable with
//   QT_LOGGING_RULES="scandisko.scan.debug=true"
// The messages use qCDebug's printf form: the stream form, qCDebug(lcScan) << ...,
// passes nothing for the macro's "...", which -Wpedantic rejects before C++20.
Q_STATIC_LOGGING_CATEGORY(lcScan, "scandisko.scan", QtInfoMsg)

namespace {

const int ProgressIntervalMs = 200;

// ---------------------------------------------------------------------------
// Worker count
//
// How many directories to list in parallel depends on the storage, not on the
// CPU. Measured (docs/ARCHITECTURE.md, "Scanner threads"):
//  - SSD/NVMe: throughput plateaus at about one thread per core and stays flat
//    up to 32 threads on 2, 4 and 16 cores (within ~4%). Surplus threads just
//    wait in the kernel, and they help when the directory data isn't cached.
//  - SSD on macOS (APFS): 6-8 threads are fastest, and more get slower, because
//    APFS serializes the metadata reads a listing waits on. Scanning "/" on an
//    M4 Pro: 8 threads 13.5-14.0 s, 14 threads 17.3-17.7 s, 32 threads 21.8 s.
//  - Network shares: per-request latency is high; throughput keeps improving
//    up to 64 threads (SMB measured), and real networks are slower still.
//  - Spinning disks: parallel access makes the heads thrash.
// Tuning the count at run time from measured throughput was tried and dropped:
// throughput swings by ±30-50% between parts of the same disk even at a fixed
// thread count, which drowns out the effect being measured.
// ---------------------------------------------------------------------------
int workersFor(ScanStorageKind kind) {
    switch (kind) {
#ifdef Q_OS_MACOS
    case ScanStorageKind::SolidState: return 8;
#else
    case ScanStorageKind::SolidState: return 32;
#endif
    case ScanStorageKind::Network: return 64;
    case ScanStorageKind::Rotational: return 1;   // still overlaps I/O with tree building
    case ScanStorageKind::Unknown: break;
    }
    return 8;   // near the SSD plateau, yet limits thrashing on an undetected HDD
}

const char* storageKindName(ScanStorageKind kind) {
    switch (kind) {
    case ScanStorageKind::SolidState: return "solid-state";
    case ScanStorageKind::Network: return "network";
    case ScanStorageKind::Rotational: return "rotational";
    case ScanStorageKind::Unknown: break;
    }
    return "unknown";
}

const int MaxWorkers = 256;

// Set SCANDISKO_SCAN_THREADS=N to override the count (benchmarking, troubleshooting).
const char* const WorkerOverrideEnv = "SCANDISKO_SCAN_THREADS";

// Path of a child entry. Built only for subfolders (to list them) and for
// top-file candidates, not for every entry.
QString childPath(const QString& dirPath, QByteArrayView utf8Name) {
    QString path = dirPath;
    if (!path.endsWith(QLatin1Char('/')) && !path.endsWith(QLatin1Char('\\'))) path += QDir::separator();
    path += QString::fromUtf8(utf8Name);
    return path;
}

} // namespace

// One path to scan. Each has its own backend, which anchors its per-volume
// state (mount boundary, hard-link dedup by file ID, which is only unique per
// volume).
struct ScanTarget {
    std::unique_ptr<ScanBackend> backend;
    QString resolved;
    bool driveRoot = false;
    ScanDiskSpace space;
    NodeIndex node = NoNode;
};

// What the scan has counted so far, for its progress reports.
struct ScanCounters {
    int itemsProcessed = 0;
    qint64 bytesAccounted = 0;
    qint64 estimatedTotalBytes = 0;   // -1: unknown
    QString currentPath;
    QElapsedTimer sinceReport;
};

namespace {

std::vector<ScanTarget> openTargets(const QStringList& paths) {
    std::vector<ScanTarget> targets;
    for (const QString& path : paths) {
        ScanTarget t;
        t.backend = std::make_unique<ScanBackend>();
        t.resolved = t.backend->normalizeRoot(path);
        t.driveRoot = t.backend->isDriveRoot(t.resolved);
        if (t.driveRoot) t.space = t.backend->queryDiskSpace(t.resolved);
        t.backend->setRoot(t.resolved);
        targets.push_back(std::move(t));
    }
    return targets;
}

// The progress estimate: the used space of every drive, when all are known; else -1.
qint64 estimateTotalBytes(const std::vector<ScanTarget>& targets) {
    qint64 total = 0;
    for (const ScanTarget& t : targets) {
        if (!t.driveRoot || !t.space.valid) return -1;
        total += t.space.total - t.space.free;
    }
    return total;
}

// One target is the tree's root. Several hang under an unnamed root, which
// ScanTree::path() leaves out. Returns the root.
NodeIndex addRoots(ScanTree& tree, std::vector<ScanTarget>& targets) {
    auto rootNameOf = [](const QString& resolved) {
        QString name = QFileInfo(resolved).fileName();
        return name.isEmpty() ? resolved : name;
    };
    NodeIndex rootIdx = NoNode;
    if (targets.size() == 1) {
        rootIdx = tree.addNode(NoNode, rootNameOf(targets[0].resolved), ScanNodeKind::Directory, 0, true);
        targets[0].node = rootIdx;
    } else {
        rootIdx = tree.addNode(NoNode, QString(), ScanNodeKind::Directory, 0, true);
        for (ScanTarget& t : targets)
            t.node = tree.addNode(rootIdx, rootNameOf(t.resolved), ScanNodeKind::Directory, 0, true);
    }
    // A folder's node is named after the folder alone; paths start from its full path.
    for (const ScanTarget& t : targets) tree.setScanRootPath(t.node, t.resolved);
    return rootIdx;
}

// Adds a listed directory's entries to the tree, and its subfolders to `newJobs`.
void addListing(const DirResult& r, ScanTree& tree, ScanCounters& counters, std::vector<DirJob>& newJobs) {
    counters.currentPath = r.path;
    for (const auto& e : r.listing.entries) {
        counters.itemsProcessed++;
        const QByteArrayView name = r.listing.name(e);
        if (e.isDir) {
            const NodeIndex dirIdx = tree.addNode(r.node, name, ScanNodeKind::Directory, 0, 0, true);
            newJobs.push_back({childPath(r.path, name), dirIdx, e.entryCount});
        } else {
            // Space on disk drives the chart and progress; the logical size
            // is kept for the tooltip.
            tree.addNode(r.node, name, ScanNodeKind::File, e.allocated, e.size, true);
            counters.bytesAccounted += e.allocated;
        }
    }
}

} // namespace

ScanEngine::ScanEngine(const QStringList& targetPaths, const QString& jobId, QObject* parent)
    : QThread(parent),
      m_targetPaths(targetPaths),
      m_jobId(jobId) {}

ScanEngine::~ScanEngine() {
    cancel();
    wait();
}

void ScanEngine::cancel() {
    m_cancelled.storeRelease(1);
}

void ScanEngine::reportProgress(ScanCounters& counters) {
    if (counters.sinceReport.elapsed() < ProgressIntervalMs) return;
    counters.sinceReport.restart();

    ScanProgress p;
    p.jobId = m_jobId;
    p.phase = ScanPhase::Scanning;
    p.itemsProcessed = counters.itemsProcessed;
    p.bytesAccounted = counters.bytesAccounted;
    p.estimatedTotalBytes = counters.estimatedTotalBytes;
    p.currentPath = counters.currentPath;
    if (counters.estimatedTotalBytes > 0)
        p.percent =
            std::min(static_cast<double>(counters.bytesAccounted) / counters.estimatedTotalBytes, 1.0);
    emit progressUpdated(p);
}

// Drives are scanned one after another; each one's folders are listed in
// parallel, sized for that drive's storage.
bool ScanEngine::listTarget(ScanTarget& target, ScanTree& tree, ScanCounters& counters) {
    const int overrideWorkers = qEnvironmentVariableIntValue(WorkerOverrideEnv);
    const ScanStorageKind storage = target.backend->storageKind(target.resolved);
    const int workerCount = overrideWorkers > 0 ? std::min(overrideWorkers, MaxWorkers) : workersFor(storage);
    qCDebug(lcScan, "scan %s storage: %s workers: %d%s", qUtf8Printable(target.resolved),
            storageKindName(storage), workerCount, overrideWorkers > 0 ? " (override)" : "");

    // In an optional so it can be stopped before the backend it uses is freed.
    std::optional<ListingPool> pool;
    pool.emplace(*target.backend, workerCount, m_cancelled);

    std::vector<DirJob> newJobs;
    std::vector<DirResult> results;
    newJobs.push_back({target.resolved, target.node, UnknownEntryCount});
    std::size_t outstanding = newJobs.size();   // submitted but not yet processed
    pool->submit(newJobs, 0);

    while (outstanding > 0) {
        if (m_cancelled.loadAcquire()) return false;   // the pool stops as it goes out of scope

        // A timeout returns an empty batch, so progress (and cancel) is
        // still serviced while a single huge directory is being listed.
        pool->takeResults(results, ProgressIntervalMs);

        for (auto& r : results) {
            --outstanding;
            if (m_cancelled.loadAcquire()) return false;
            if (!r.listing.accessible) {
                tree.node(r.node).setAccessible(false);
                continue;
            }
            addListing(r, tree, counters, newJobs);
            // Back to the worker that listed the parent (see ListingPool).
            outstanding += newJobs.size();
            pool->submit(newJobs, r.worker);
        }
        reportProgress(counters);
    }

    // This drive is listed. Free its backend now, and with it the set of file
    // IDs seen for hard links (several MB on a big drive), instead of keeping
    // it through the other drives and the results.
    pool.reset();
    target.backend.reset();
    return true;
}

// Runs on the engine thread, which is the only thread that builds the tree.
// Directory listing is spread over a ListingPool; each finished listing comes
// back here, its children are appended to the tree, and its subdirectories are
// queued for the workers.
void ScanEngine::run() {
    std::vector<ScanTarget> targets = openTargets(m_targetPaths);
    if (targets.empty()) {
        emit scanError(QStringLiteral("Nothing to scan"));
        return;
    }
    auto tree = std::make_unique<ScanTree>();
    const NodeIndex rootIdx = addRoots(*tree, targets);

    ScanCounters counters;
    counters.estimatedTotalBytes = estimateTotalBytes(targets);
    counters.currentPath = targets[0].resolved;
    counters.sinceReport.start();
    QElapsedTimer scanTimer;
    scanTimer.start();

    try {
        for (ScanTarget& target : targets)
            if (!listTarget(target, *tree, counters)) return;   // cancelled; the tree is freed
        qCDebug(lcScan, "listing done in %lld ms, %u nodes", static_cast<long long>(scanTimer.elapsed()),
                static_cast<unsigned>(tree->nodeCount()));

#ifdef SCANDISKO_DEV_TOOLS
        // Endless scan: the scan screen stays, music and all, until the scan
        // is cancelled; it never goes on to the results.
        if (m_endless) {
            while (!m_cancelled.loadAcquire()) QThread::msleep(50);
            return;
        }
#endif

        std::vector<ScannedTarget> scanned;
        scanned.reserve(targets.size());
        for (const ScanTarget& t : targets) scanned.push_back({t.node, t.driveRoot, t.space});
        finalizeTree(*tree, rootIdx, scanned);

        ScanProgress p;
        p.jobId = m_jobId;
        p.phase = ScanPhase::Finalizing;
        p.itemsProcessed = counters.itemsProcessed;
        p.bytesAccounted = counters.bytesAccounted;
        p.estimatedTotalBytes = counters.estimatedTotalBytes;
        p.currentPath = targets.back().resolved;
        p.percent = counters.estimatedTotalBytes > 0 ? 1.0 : -1.0;
        emit progressUpdated(p);

        emit scanCompleted(tree.release());
    } catch (const std::exception& e) {
        emit scanError(QString::fromStdString(e.what()));
    } catch (...) {
        emit scanError(QStringLiteral("Unknown error during scan"));
    }
}
