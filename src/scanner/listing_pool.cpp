#include "scanner/listing_pool.h"
#include "scanner/scan_backend.h"
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <exception>
#include <memory>
#include <mutex>
#include <utility>
#include <vector>

namespace {

// A directory with at least this many entries is prefetched by all workers
// before it is listed (ScanBackend::prefetch()). On APFS a 100,000-entry cache
// folder took 3-9 s to list on one thread and 1 s this way. A lower threshold
// (4,000) prefetched 34 folders instead of 6 and made the scan slower.
const uint32_t PrefetchMinEntries = 16000;

} // namespace

ListingPool::ListingPool(ScanBackend& backend, int workerCount, const QAtomicInt& cancelled)
    : m_backend(backend),
      m_cancelled(cancelled),
      m_queues(new WorkerQueue[workerCount]),
      m_workerCount(workerCount) {
    m_threads.reserve(workerCount);
    for (int i = 0; i < workerCount; ++i) m_threads.emplace_back([this, i] { workerLoop(i); });
}

ListingPool::~ListingPool() {
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_stop.store(true);
    }
    m_wake.notify_all();
    for (auto& t : m_threads) t.join();
}

void ListingPool::submit(std::vector<DirJob>& jobs, int worker) {
    if (jobs.empty()) return;
    const long count = static_cast<long>(jobs.size());
    {
        WorkerQueue& q = m_queues[worker];
        std::lock_guard<std::mutex> lock(q.mutex);
        for (auto& job : jobs) q.jobs.push_back(std::move(job));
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
    for (long i = 0; i < wakeups; ++i) m_wake.notify_one();
}

void ListingPool::takeResults(std::vector<DirResult>& out, int timeoutMs) {
    out.clear();
    std::unique_lock<std::mutex> lock(m_mutex);
    m_resultReady.wait_for(lock, std::chrono::milliseconds(timeoutMs),
                           [this] { return !m_results.empty() || m_error; });
    if (m_error) std::rethrow_exception(m_error);
    out.swap(m_results);
}

void ListingPool::workerLoop(int self) {
    uint32_t seed = 0x9E3779B9u * static_cast<uint32_t>(self + 1);
    while (!m_stop.load()) {
        // A prefetch in progress comes first: the scan waits for that
        // directory, and the sooner it's done the sooner its workers are
        // free again.
        if (helpPrefetch()) continue;
        DirJob job;
        if (!takeJob(self, job, seed)) {
            std::unique_lock<std::mutex> lock(m_mutex);
            m_wake.wait(lock,
                        [this] { return m_stop.load() || m_queued.load() > 0 || !m_prefetches.empty(); });
            continue;
        }
        if (!listJob(self, job)) return;
    }
}

bool ListingPool::takeJob(int self, DirJob& job, uint32_t& seed) {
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
    if (m_queued.load() <= 0) return false;
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;   // xorshift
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

bool ListingPool::listJob(int self, DirJob& job) {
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
            if (!m_cancelled.loadAcquire()) result.listing = m_backend.listDirectory(result.path);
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

bool ListingPool::helpPrefetch() {
    if (m_prefetchCount.load() == 0) return false;
    std::shared_ptr<ScanPrefetch> p;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_prefetches.empty()) return false;
        p = m_prefetches.front();
    }
    runPrefetch(p);
    return true;
}

void ListingPool::runPrefetch(const std::shared_ptr<ScanPrefetch>& p) {
    while (!m_cancelled.loadAcquire() && p->runChunk()) {}
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = std::find(m_prefetches.begin(), m_prefetches.end(), p);
    if (it != m_prefetches.end()) m_prefetches.erase(it);
    m_prefetchCount.store(static_cast<int>(m_prefetches.size()));
}
