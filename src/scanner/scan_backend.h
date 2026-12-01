#pragma once

#include <QByteArray>
#include <QByteArrayView>
#include <QString>
#include <cstdint>
#include <memory>
#include <vector>

// Platform-specific filesystem enumeration backend.
//
// Exactly one implementation file is compiled per platform (selected by
// CMakeLists.txt): scan_backend_win.cpp, scan_backend_mac.cpp, or
// scan_backend_generic.cpp. The shared, platform-independent traversal lives in
// scan_engine.cpp and talks only to this interface.

struct ScanDirEntry {
    uint32_t nameOffset = 0;   // UTF-8 name: bytes [nameOffset, +nameLength) of
    uint32_t nameLength = 0;   // ScanDirListing::names
    bool isDir = false;
    qint64 size = 0;           // logical size ("real size"), files only
    qint64 allocated = 0;      // space on disk, files only
};

// One directory's entries. Names are packed into a single UTF-8 buffer, the
// format the ScanTree stores, so a listing costs a couple of allocations rather
// than several per entry, and names are converted once. Full paths are not
// built here; the engine builds them only for what needs one.
struct ScanDirListing {
    bool accessible = true;
    QByteArray names;
    std::vector<ScanDirEntry> entries;

    QByteArrayView name(const ScanDirEntry& e) const {
        return QByteArrayView(names.constData() + e.nameOffset, e.nameLength);
    }

    // Appends an entry whose name is already in `names`, starting at `nameOffset`.
    void add(qsizetype nameOffset, bool isDir, qint64 size, qint64 allocated) {
        ScanDirEntry e;
        e.nameOffset = static_cast<uint32_t>(nameOffset);
        e.nameLength = static_cast<uint32_t>(names.size() - nameOffset);
        e.isDir = isDir;
        e.size = size;
        e.allocated = allocated;
        entries.push_back(e);
    }

    void add(QByteArrayView utf8Name, bool isDir, qint64 size, qint64 allocated) {
        const qsizetype offset = names.size();
        names.append(utf8Name);
        add(offset, isDir, size, allocated);
    }
};

// What kind of storage a scan target lives on. Decides how many directories
// the engine lists in parallel: the best count depends on per-directory latency
// and seek cost, not on the CPU.
enum class ScanStorageKind {
    Unknown,      // couldn't tell (e.g. a USB bridge that hides the drive type)
    SolidState,   // SSD / NVMe: no seek penalty
    Rotational,   // spinning disk: parallel access makes the heads thrash
    Network,      // remote share: high latency per request
};

struct ScanDiskSpace {
    bool valid = false;
    qint64 total = 0;
    qint64 free = 0;
};

class ScanBackend {
public:
    ScanBackend();
    ~ScanBackend();

    ScanBackend(const ScanBackend&) = delete;
    ScanBackend& operator=(const ScanBackend&) = delete;

    // Normalize the user-supplied target into the canonical root path used for
    // the rest of the scan (e.g. "C:" -> "C:\\" on Windows).
    QString normalizeRoot(const QString& path) const;

    // True when the path is a volume/drive root that warrants free-space and
    // [Inaccessible] accounting.
    bool isDriveRoot(const QString& path) const;

    // Total/free bytes for the volume containing `path`. valid==false when the
    // query is unsupported or fails.
    ScanDiskSpace queryDiskSpace(const QString& path) const;

    // Classify the storage holding `path` (see ScanStorageKind).
    ScanStorageKind storageKind(const QString& path) const;

    // Anchor the scan at `resolvedRoot`. Backends that enforce mount boundaries
    // or deduplicate inodes capture per-scan state here.
    void setRoot(const QString& resolvedRoot);

    // Enumerate one directory (non-recursive). Files report both their logical
    // size and the space they take on disk (sparse and compressed files take
    // less, small files more, rounded up to whole clusters). Implementations skip "." / "..",
    // symlinks/reparse points, entries crossing a mount boundary, and (where
    // supported) hard-link/clone duplicates already seen this scan.
    //
    // Thread-safety: after setRoot(), the engine calls this concurrently from
    // several worker threads, so any shared per-scan state must be synchronized.
    ScanDirListing listDirectory(const QString& dirPath);

private:
    struct Impl;
    std::unique_ptr<Impl> d;
};
