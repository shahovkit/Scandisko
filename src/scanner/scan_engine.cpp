#include "scan_engine.h"
#include "scan_backend.h"
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QLoggingCategory>
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <exception>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

// Scan diagnostics (worker count, timing). Off by default; enable with
//   QT_LOGGING_RULES="scandisko.scan.debug=true"
Q_LOGGING_CATEGORY(lcScan, "scandisko.scan", QtInfoMsg)

namespace {

const int TopFilesCount = 20;
const int ProgressIntervalMs = 200;

// ---------------------------------------------------------------------------
// Worker count
//
// How many directories to list in parallel depends on the storage, not on the
// CPU. Measured (docs/scan-performance.md):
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
    case ScanStorageKind::Network:    return 64;
    case ScanStorageKind::Rotational: return 1;   // still overlaps I/O with tree building
    case ScanStorageKind::Unknown:    break;
    }
    return 8;   // near the SSD plateau, yet limits thrashing on an undetected HDD
}

const char* storageKindName(ScanStorageKind kind) {
    switch (kind) {
    case ScanStorageKind::SolidState: return "solid-state";
    case ScanStorageKind::Network:    return "network";
    case ScanStorageKind::Rotational: return "rotational";
    case ScanStorageKind::Unknown:    break;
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
    if (!path.endsWith(QLatin1Char('/')) && !path.endsWith(QLatin1Char('\\')))
        path += QDir::separator();
    path += QString::fromUtf8(utf8Name);
    return path;
}

struct DirJob {
    QString path;
    NodeIndex node;
};

struct DirResult {
    QString path;
    NodeIndex node;
    ScanDirListing listing;
};

// Lists directories on a pool of worker threads. The engine thread hands in
// directories with submit() and collects finished listings with takeResults().
// Workers never touch the ScanTree; the engine thread is its only writer.
class ListingPool {
public:
    ListingPool(ScanBackend& backend, int workerCount, const QAtomicInt& cancelled)
        : m_backend(backend), m_cancelled(cancelled)
    {
        m_threads.reserve(workerCount);
        for (int i = 0; i < workerCount; ++i)
            m_threads.emplace_back([this] { workerLoop(); });
    }

    // Stops the workers and waits for them. A worker inside listDirectory()
    // finishes that one directory first.
    ~ListingPool() {
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_stop = true;
        }
        m_jobReady.notify_all();
        for (auto& t : m_threads)
            t.join();
    }

    ListingPool(const ListingPool&) = delete;
    ListingPool& operator=(const ListingPool&) = delete;

    // Queues `jobs` (moved out; the vector is left empty).
    void submit(std::vector<DirJob>& jobs) {
        if (jobs.empty()) return;
        // Wake one worker per job (not all of them) to avoid a thundering herd.
        const size_t wakeups = std::min(jobs.size(), m_threads.size());
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            for (auto& job : jobs)
                m_jobs.push_back(std::move(job));
        }
        jobs.clear();
        for (size_t i = 0; i < wakeups; ++i)
            m_jobReady.notify_one();
    }

    // Waits up to `timeoutMs` for listings, then moves every finished one into
    // `out` (which is cleared first). Rethrows an exception raised by a worker.
    void takeResults(std::vector<DirResult>& out, int timeoutMs) {
        out.clear();
        std::unique_lock<std::mutex> lock(m_mutex);
        m_resultReady.wait_for(lock, std::chrono::milliseconds(timeoutMs),
                               [this] { return !m_results.empty() || m_error; });
        if (m_error)
            std::rethrow_exception(m_error);
        out.swap(m_results);
    }

private:
    void workerLoop() {
        for (;;) {
            DirJob job;
            {
                std::unique_lock<std::mutex> lock(m_mutex);
                m_jobReady.wait(lock, [this] { return m_stop || !m_jobs.empty(); });
                if (m_stop) return;
                // LIFO keeps the traversal roughly depth-first, which keeps the
                // queue short and nearby directories close together in time.
                job = std::move(m_jobs.back());
                m_jobs.pop_back();
            }

            DirResult result{std::move(job.path), job.node, {}};
            try {
                // After a cancel the engine discards results, so skip the I/O.
                if (!m_cancelled.loadAcquire())
                    result.listing = m_backend.listDirectory(result.path);
            } catch (...) {
                {
                    std::lock_guard<std::mutex> lock(m_mutex);
                    if (!m_error) m_error = std::current_exception();
                }
                m_resultReady.notify_one();
                return;
            }

            {
                std::lock_guard<std::mutex> lock(m_mutex);
                m_results.push_back(std::move(result));
            }
            m_resultReady.notify_one();
        }
    }

    ScanBackend& m_backend;
    const QAtomicInt& m_cancelled;

    std::mutex m_mutex;                      // guards everything below
    std::condition_variable m_jobReady;
    std::condition_variable m_resultReady;
    std::vector<DirJob> m_jobs;
    std::vector<DirResult> m_results;
    std::exception_ptr m_error;
    bool m_stop = false;

    std::vector<std::thread> m_threads;      // last: started after the rest is ready
};

} // namespace

ScanEngine::ScanEngine(const QStringList& targetPaths, const QString& jobId, QObject* parent)
    : QThread(parent), m_targetPaths(targetPaths), m_jobId(jobId)
{
}

ScanEngine::~ScanEngine() {
    cancel();
    wait();
}

void ScanEngine::cancel() {
    m_cancelled.storeRelease(1);
}

void ScanEngine::insertTopFile(QVector<TopFileEntry>& topFiles, const TopFileEntry& entry) const {
    if (topFiles.size() < TopFilesCount || entry.size > topFiles.last().size) {
        topFiles.append(entry);
        std::sort(topFiles.begin(), topFiles.end(),
                  [](const TopFileEntry& a, const TopFileEntry& b) { return a.size > b.size; });
        if (topFiles.size() > TopFilesCount)
            topFiles.removeLast();
    }
}

// Runs on the engine thread, which is the only thread that builds the tree.
// Directory listing is spread over a ListingPool; each finished listing comes
// back here, its children are appended to the tree, and its subdirectories are
// queued for the workers.
void ScanEngine::run() {
    // One backend per target: each anchors its own per-volume state (mount
    // boundary, hard-link dedup by file ID, which is only unique per volume).
    struct Target {
        std::unique_ptr<ScanBackend> backend;
        QString resolved;
        bool driveRoot = false;
        ScanDiskSpace space;
        NodeIndex node = NoNode;
        QStringList inaccessibleDirs;
    };
    std::vector<Target> targets;
    for (const QString& path : m_targetPaths) {
        Target t;
        t.backend = std::make_unique<ScanBackend>();
        t.resolved = t.backend->normalizeRoot(path);
        t.driveRoot = t.backend->isDriveRoot(t.resolved);
        if (t.driveRoot)
            t.space = t.backend->queryDiskSpace(t.resolved);
        t.backend->setRoot(t.resolved);
        targets.push_back(std::move(t));
    }
    if (targets.empty()) {
        emit scanError(QStringLiteral("Nothing to scan"));
        return;
    }

    // Progress estimate: the used space of every drive, when all are known.
    qint64 estimatedTotalBytes = 0;
    for (const Target& t : targets) {
        if (!t.driveRoot || !t.space.valid) {
            estimatedTotalBytes = -1;
            break;
        }
        estimatedTotalBytes += t.space.total - t.space.free;
    }

    auto rootNameOf = [](const QString& resolved) {
        QString name = QFileInfo(resolved).fileName();
        return name.isEmpty() ? resolved : name;
    };

    // One target is the tree's root. Several hang under an unnamed root, which
    // ScanTree::path() leaves out.
    auto tree = std::make_unique<ScanTree>();
    NodeIndex rootIdx;
    if (targets.size() == 1) {
        rootIdx = tree->addNode(NoNode, rootNameOf(targets[0].resolved), ScanNodeKind::Directory, 0, true);
        targets[0].node = rootIdx;
    } else {
        rootIdx = tree->addNode(NoNode, QString(), ScanNodeKind::Directory, 0, true);
        for (Target& t : targets)
            t.node = tree->addNode(rootIdx, rootNameOf(t.resolved), ScanNodeKind::Directory, 0, true);
    }

    int itemsProcessed = 0;
    qint64 bytesAccounted = 0;
    QString currentPath = targets[0].resolved;
    QVector<TopFileEntry> topFiles;

    QElapsedTimer scanTimer;
    scanTimer.start();
    QElapsedTimer progressTimer;
    progressTimer.start();

    auto emitProgressFn = [&](ScanPhase phase) {
        if (progressTimer.elapsed() < ProgressIntervalMs) return;
        progressTimer.restart();

        ScanProgress p;
        p.jobId = m_jobId;
        p.phase = phase;
        p.itemsProcessed = itemsProcessed;
        p.bytesAccounted = bytesAccounted;
        p.estimatedTotalBytes = estimatedTotalBytes;
        p.currentPath = currentPath;
        p.topFiles = topFiles;
        if (estimatedTotalBytes > 0)
            p.percent = std::min(static_cast<double>(bytesAccounted) / estimatedTotalBytes, 1.0);
        emit progressUpdated(p);
    };

    const int overrideWorkers = qEnvironmentVariableIntValue(WorkerOverrideEnv);

    try {
        // Drives are scanned one after another; each one's folders are listed
        // in parallel, sized for that drive's storage.
        for (Target& target : targets) {
            const ScanStorageKind storage = target.backend->storageKind(target.resolved);
            const int workerCount = overrideWorkers > 0 ? std::min(overrideWorkers, MaxWorkers)
                                                        : workersFor(storage);
            qCDebug(lcScan) << "scan" << target.resolved << "storage:" << storageKindName(storage)
                            << "workers:" << workerCount << (overrideWorkers > 0 ? "(override)" : "");

            ListingPool pool(*target.backend, workerCount, m_cancelled);

            std::vector<DirJob> newJobs;
            std::vector<DirResult> results;
            newJobs.push_back({target.resolved, target.node});
            size_t outstanding = newJobs.size();   // submitted but not yet processed
            pool.submit(newJobs);

            while (outstanding > 0) {
                if (m_cancelled.loadAcquire()) return;   // pool + tree cleaned up by RAII

                // A timeout returns an empty batch, so progress (and cancel) is
                // still serviced while a single huge directory is being listed.
                pool.takeResults(results, ProgressIntervalMs);

                for (auto& r : results) {
                    --outstanding;
                    if (m_cancelled.loadAcquire()) return;

                    if (!r.listing.accessible) {
                        tree->node(r.node).setAccessible(false);
                        target.inaccessibleDirs.append(r.path);
                        continue;
                    }

                    currentPath = r.path;
                    for (const auto& e : r.listing.entries) {
                        itemsProcessed++;
                        const QByteArrayView name = r.listing.name(e);
                        if (e.isDir) {
                            NodeIndex dirIdx = tree->addNode(r.node, name, ScanNodeKind::Directory,
                                                             0, 0, true);
                            newJobs.push_back({childPath(r.path, name), dirIdx});
                        } else {
                            // Space on disk drives the chart and progress; the
                            // logical size is kept for the tooltip.
                            tree->addNode(r.node, name, ScanNodeKind::File,
                                          e.allocated, e.size, true);
                            bytesAccounted += e.allocated;
                            if (topFiles.size() < TopFilesCount || e.allocated > topFiles.last().size)
                                insertTopFile(topFiles, {childPath(r.path, name),
                                                         QString::fromUtf8(name), e.allocated});
                        }
                    }
                }

                outstanding += newJobs.size();
                pool.submit(newJobs);
                emitProgressFn(ScanPhase::Scanning);
            }
        }
        qCDebug(lcScan) << "listing done in" << scanTimer.elapsed() << "ms,"
                        << tree->nodeCount() << "nodes";

        // Roll folder sizes up. Every node so far was added after its parent,
        // which rollUpSizes() relies on.
        tree->rollUpSizes();

        // Drive roots: add free-space and inaccessible nodes, and size the
        // drive as its capacity.
        for (Target& t : targets) {
            if (!t.driveRoot || !t.space.valid) continue;
            const qint64 scannedSize = tree->size(t.node);
            const qint64 occupied = t.space.total - t.space.free;

            NodeIndex freeIdx = tree->prependChild(t.node, QStringLiteral("Free"),
                                                   ScanNodeKind::FreeSpace, t.space.free, true);

            qint64 inaccessibleSize = std::max(occupied - scannedSize, qint64(0));
            inaccessibleSize = std::min(inaccessibleSize, occupied);
            NodeIndex inaccIdx = tree->insertAfter(t.node, freeIdx,
                                                   QStringLiteral("[Inaccessible]"),
                                                   ScanNodeKind::Inaccessible, inaccessibleSize, false);
            tree->setInaccessibleDirs(inaccIdx, t.inaccessibleDirs);

            // The drive's capacity: no separate real size to show for it.
            tree->setSizes(t.node, t.space.total, t.space.total);
        }

        // Several targets: the unnamed root is the sum of its drives.
        if (targets.size() > 1) {
            qint64 size = 0, logical = 0;
            for (const Target& t : targets) {
                size += tree->size(t.node);
                logical += tree->logicalSize(t.node);
            }
            tree->setSizes(rootIdx, size, logical);
        }

        // Final progress
        {
            ScanProgress p;
            p.jobId = m_jobId;
            p.phase = ScanPhase::Finalizing;
            p.itemsProcessed = itemsProcessed;
            p.bytesAccounted = bytesAccounted;
            p.estimatedTotalBytes = estimatedTotalBytes;
            p.currentPath = targets.back().resolved;
            p.topFiles = topFiles;
            p.percent = (estimatedTotalBytes > 0) ? 1.0 : -1.0;
            emit progressUpdated(p);
        }

        emit scanCompleted(tree.release());
    } catch (const std::exception& e) {
        emit scanError(QString::fromStdString(e.what()));
    } catch (...) {
        emit scanError("Unknown error during scan");
    }
}
