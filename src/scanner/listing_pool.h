#pragma once

#include "core/scan_tree.h"
#include "scanner/scan_backend.h"
#include <QAtomicInt>
#include <QString>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <exception>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

// A directory to list, and the tree node its entries go under.
struct DirJob {
    QString path;
    NodeIndex node = NoNode;
    uint32_t entryCount = UnknownEntryCount;   // as the backend reported it
};

// A listed directory.
struct DirResult {
    QString path;
    NodeIndex node;
    int worker;   // which worker listed it; its subfolders go back there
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
    ListingPool(ScanBackend& backend, int workerCount, const QAtomicInt& cancelled);

    // Stops the workers and waits for them. A worker inside listDirectory()
    // finishes that one directory first.
    ~ListingPool();

    ListingPool(const ListingPool&) = delete;
    ListingPool& operator=(const ListingPool&) = delete;

    // Queues `jobs` for `worker` (moved out; the vector is left empty).
    void submit(std::vector<DirJob>& jobs, int worker);

    // Waits up to `timeoutMs` for listings, then moves every finished one into
    // `out` (which is cleared first). Rethrows an exception raised by a worker.
    void takeResults(std::vector<DirResult>& out, int timeoutMs);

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

    void workerLoop(int self);
    // Own queue newest first, else another worker's oldest.
    bool takeJob(int self, DirJob& job, uint32_t& seed);
    // Lists one directory and hands the result to the engine. Returns false
    // after an exception, which ends this worker.
    bool listJob(int self, DirJob& job);
    // Joins a prefetch that still has work to hand out, if there is one.
    bool helpPrefetch();
    // Works on `p` until it has nothing left to start, then withdraws it so
    // no other worker picks it up. The worker that started it then lists the
    // directory, while others may still finish their last chunk.
    void runPrefetch(const std::shared_ptr<ScanPrefetch>& p);

    ScanBackend& m_backend;
    const QAtomicInt& m_cancelled;

    std::unique_ptr<WorkerQueue[]> m_queues;
    const int m_workerCount;
    // Jobs across all queues. Raised after a push and lowered after a pop, so
    // it can briefly read low (even below 0); a worker then just looks again.
    std::atomic<long> m_queued{0};
    std::atomic<bool> m_stop{false};
    std::atomic<int> m_prefetchCount{0};   // m_prefetches.size(), read without the lock

    std::mutex m_mutex;               // guards the members below, and sleeping
    std::condition_variable m_wake;   // jobs, a prefetch or stop
    std::condition_variable m_resultReady;
    std::vector<DirResult> m_results;
    std::vector<std::shared_ptr<ScanPrefetch>> m_prefetches;   // with work left to hand out
    std::exception_ptr m_error;

    std::vector<std::thread> m_threads;   // last: started after the rest is ready
};
