#include "scan_engine.h"
#include "scan_backend.h"
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QLoggingCategory>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <exception>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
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

// A directory with at least this many entries is prefetched by all workers
// before it is listed (ScanBackend::prefetch()). On APFS a 100,000-entry cache
// folder took 3-9 s to list on one thread and 1 s this way. A lower threshold
// (4,000) prefetched 34 folders instead of 6 and made the scan slower.
const uint32_t PrefetchMinEntries = 16000;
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
    uint32_t entryCount;   // UnknownEntryCount if the backend didn't say
};

struct DirResult {
    QString path;
    NodeIndex node;
    int worker;            // which worker listed it; its subfolders go back there
    ScanDirListing listing;
};

// Lists directories on a pool of worker threads. The engine thread hands in
// directories with submit() and collects finished listings with takeResults().
// Workers never touch the ScanTree; the engine thread is its only writer.
//
// Each worker has its own queue. The subfolders of a listing go to the queue
// of the worker that listed it, which takes the newest first (depth-first), so
// each worker stays in its own part of the tree. An idle worker takes the
// oldest entry of another worker's queue: the folder nearest the top, which
// carries the most work with it. On APFS this was 7% faster than one shared
// queue, with a third less kernel time, as the workers no longer interleave
// inside the same folders.
class ListingPool {
public:
    ListingPool(ScanBackend& backend, int workerCount, const QAtomicInt& cancelled)
        : m_backend(backend), m_cancelled(cancelled),
          m_queues(new WorkerQueue[workerCount]), m_workerCount(workerCount)
    {
        m_threads.reserve(workerCount);
        for (int i = 0; i < workerCount; ++i)
            m_threads.emplace_back([this, i] { workerLoop(i); });
    }

    // Stops the workers and waits for them. A worker inside listDirectory()
    // finishes that one directory first.
    ~ListingPool() {
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_stop.store(true);
        }
        m_wake.notify_all();
        for (auto& t : m_threads)
            t.join();
    }

    ListingPool(const ListingPool&) = delete;
    ListingPool& operator=(const ListingPool&) = delete;

    // Queues `jobs` for `worker` (moved out; the vector is left empty).
    void submit(std::vector<DirJob>& jobs, int worker) {
        if (jobs.empty()) return;
        const long count = static_cast<long>(jobs.size());
        {
            WorkerQueue& q = m_queues[worker];
            std::lock_guard<std::mutex> lock(q.mutex);
            for (auto& job : jobs)
                q.jobs.push_back(std::move(job));
        }
        jobs.clear();
        {
            // Under m_mutex, so a worker checking m_queued before it sleeps
            // can't miss the wake-up.
            std::lock_guard<std::mutex> lock(m_mutex);
            m_queued.fetch_add(count);
        }
        // Wake one worker per job (not all of them) to avoid a thundering herd.
        const long wakeups = std::min<long>(count, m_workerCount);
        for (long i = 0; i < wakeups; ++i)
            m_wake.notify_one();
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
#ifdef _MSC_VER
#pragma warning(push)
// C4324 "structure was padded due to alignment specifier": the padding is the point.
#pragma warning(disable : 4324)
#endif
    struct alignas(64) WorkerQueue {   // own cache line: no false sharing
        std::mutex mutex;
        std::deque<DirJob> jobs;
    };
#ifdef _MSC_VER
#pragma warning(pop)
#endif

    void workerLoop(int self) {
        uint32_t seed = 0x9E3779B9u * static_cast<uint32_t>(self + 1);
        while (!m_stop.load()) {
            // A prefetch in progress comes first: the scan waits for that
            // directory, and the sooner it's done the sooner its workers are
            // free again.
            if (helpPrefetch())
                continue;
            DirJob job;
            if (!takeJob(self, job, seed)) {
                std::unique_lock<std::mutex> lock(m_mutex);
                m_wake.wait(lock, [this] {
                    return m_stop.load() || m_queued.load() > 0 || !m_prefetches.empty();
                });
                continue;
            }
            if (!listJob(self, job))
                return;
        }
    }

    // Own queue newest first, else another worker's oldest.
    bool takeJob(int self, DirJob& job, uint32_t& seed) {
        {
            WorkerQueue& q = m_queues[self];
            std::lock_guard<std::mutex> lock(q.mutex);
            if (!q.jobs.empty()) {
                job = std::move(q.jobs.back());
                q.jobs.pop_back();
                m_queued.fetch_sub(1);
                return true;
            }
        }
        if (m_queued.load() <= 0)
            return false;
        seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;   // xorshift
        const int start = static_cast<int>(seed % static_cast<uint32_t>(m_workerCount));
        for (int k = 0; k < m_workerCount; ++k) {
            const int victim = (start + k) % m_workerCount;
            if (victim == self) continue;
            WorkerQueue& q = m_queues[victim];
            std::lock_guard<std::mutex> lock(q.mutex);
            if (!q.jobs.empty()) {
                job = std::move(q.jobs.front());
                q.jobs.pop_front();
                m_queued.fetch_sub(1);
                return true;
            }
        }
        return false;
    }

    // Lists one directory and hands the result to the engine. Returns false
    // after an exception, which ends this worker.
    bool listJob(int self, DirJob& job) {
        DirResult result{std::move(job.path), job.node, self, {}};
        try {
            // After a cancel the engine discards results, so skip the I/O.
            if (!m_cancelled.loadAcquire()) {
                if (job.entryCount != UnknownEntryCount && job.entryCount >= PrefetchMinEntries
                        && m_workerCount > 1) {
                    if (std::shared_ptr<ScanPrefetch> p = m_backend.prefetch(result.path)) {
                        {
                            std::lock_guard<std::mutex> lock(m_mutex);
                            m_prefetches.push_back(p);
                            m_prefetchCount.store(static_cast<int>(m_prefetches.size()));
                        }
                        m_wake.notify_all();
                        runPrefetch(p);
                    }
                }
                // A cancel cuts a prefetch short; don't then list the folder cold.
                if (!m_cancelled.loadAcquire())
                    result.listing = m_backend.listDirectory(result.path);
            }
        } catch (...) {
            {
                std::lock_guard<std::mutex> lock(m_mutex);
                if (!m_error) m_error = std::current_exception();
            }
            m_resultReady.notify_one();
            return false;
        }

        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_results.push_back(std::move(result));
        }
        m_resultReady.notify_one();
        return true;
    }

    // Joins a prefetch that still has work to hand out, if there is one.
    bool helpPrefetch() {
        if (m_prefetchCount.load() == 0)
            return false;
        std::shared_ptr<ScanPrefetch> p;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            if (m_prefetches.empty())
                return false;
            p = m_prefetches.front();
        }
        runPrefetch(p);
        return true;
    }

    // Works on `p` until it has nothing left to start, then withdraws it so
    // no other worker picks it up. The worker that started it then lists the
    // directory, while others may still finish their last chunk.
    void runPrefetch(const std::shared_ptr<ScanPrefetch>& p) {
        while (!m_cancelled.loadAcquire() && p->runChunk()) {}
        std::lock_guard<std::mutex> lock(m_mutex);
        auto it = std::find(m_prefetches.begin(), m_prefetches.end(), p);
        if (it != m_prefetches.end())
            m_prefetches.erase(it);
        m_prefetchCount.store(static_cast<int>(m_prefetches.size()));
    }

    ScanBackend& m_backend;
    const QAtomicInt& m_cancelled;

    std::unique_ptr<WorkerQueue[]> m_queues;
    const int m_workerCount;
    // Jobs across all queues. Raised after a push and lowered after a pop, so
    // it can briefly read low (even below 0); a worker then just looks again.
    std::atomic<long> m_queued{0};
    std::atomic<bool> m_stop{false};
    std::atomic<int> m_prefetchCount{0};     // m_prefetches.size(), read without the lock

    std::mutex m_mutex;                      // guards the members below, and sleeping
    std::condition_variable m_wake;          // jobs, a prefetch or stop
    std::condition_variable m_resultReady;
    std::vector<DirResult> m_results;
    std::vector<std::shared_ptr<ScanPrefetch>> m_prefetches;   // with work left to hand out
    std::exception_ptr m_error;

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
    // A folder's node is named after the folder alone; paths start from its full path.
    for (const Target& t : targets)
        tree->setScanRootPath(t.node, t.resolved);

    int itemsProcessed = 0;
    qint64 bytesAccounted = 0;
    QString currentPath = targets[0].resolved;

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
            qCDebug(lcScan, "scan %s storage: %s workers: %d%s", qUtf8Printable(target.resolved),
                    storageKindName(storage), workerCount, overrideWorkers > 0 ? " (override)" : "");

            // In an optional so it can be stopped before the backend it uses is freed.
            std::optional<ListingPool> pool;
            pool.emplace(*target.backend, workerCount, m_cancelled);

            std::vector<DirJob> newJobs;
            std::vector<DirResult> results;
            newJobs.push_back({target.resolved, target.node, UnknownEntryCount});
            size_t outstanding = newJobs.size();   // submitted but not yet processed
            pool->submit(newJobs, 0);

            while (outstanding > 0) {
                if (m_cancelled.loadAcquire()) return;   // pool + tree cleaned up by RAII

                // A timeout returns an empty batch, so progress (and cancel) is
                // still serviced while a single huge directory is being listed.
                pool->takeResults(results, ProgressIntervalMs);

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
                            newJobs.push_back({childPath(r.path, name), dirIdx, e.entryCount});
                        } else {
                            // Space on disk drives the chart and progress; the
                            // logical size is kept for the tooltip.
                            tree->addNode(r.node, name, ScanNodeKind::File,
                                          e.allocated, e.size, true);
                            bytesAccounted += e.allocated;
                        }
                    }

                    // Back to the worker that listed the parent (see ListingPool).
                    outstanding += newJobs.size();
                    pool->submit(newJobs, r.worker);
                }

                emitProgressFn(ScanPhase::Scanning);
            }

            // This drive is listed. Free its backend now, and with it the set
            // of file IDs seen for hard links (several MB on a big drive),
            // instead of keeping it through the other drives and the results.
            pool.reset();
            target.backend.reset();
        }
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

        // No more nodes: return the arrays' unused room (about 30 MB on a
        // 600k-item drive) before the tree is handed to the results.
        tree->finishBuilding();

        // Final progress
        {
            ScanProgress p;
            p.jobId = m_jobId;
            p.phase = ScanPhase::Finalizing;
            p.itemsProcessed = itemsProcessed;
            p.bytesAccounted = bytesAccounted;
            p.estimatedTotalBytes = estimatedTotalBytes;
            p.currentPath = targets.back().resolved;
                p.percent = (estimatedTotalBytes > 0) ? 1.0 : -1.0;
            emit progressUpdated(p);
        }

        emit scanCompleted(tree.release());
    } catch (const std::exception& e) {
        emit scanError(QString::fromStdString(e.what()));
    } catch (...) {
        emit scanError(QStringLiteral("Unknown error during scan"));
    }
}
