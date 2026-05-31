#pragma once

#include <QString>
#include <QVector>
#include <memory>

// Platform-specific filesystem enumeration backend.
//
// Exactly one implementation file is compiled per platform (selected by
// CMakeLists.txt): scan_backend_win.cpp, scan_backend_mac.cpp, or
// scan_backend_generic.cpp. The shared, platform-independent traversal lives in
// scan_engine.cpp and talks only to this interface.

struct ScanDirEntry {
    QString name;
    QString fullPath;
    bool isDir = false;
    qint64 size = 0;   // logical size, files only
};

struct ScanDirListing {
    bool accessible = true;
    QVector<ScanDirEntry> entries;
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

    // Anchor the scan at `resolvedRoot`. Backends that enforce mount boundaries
    // or deduplicate inodes capture per-scan state here.
    void setRoot(const QString& resolvedRoot);

    // Enumerate one directory (non-recursive). Implementations skip "." / "..",
    // symlinks/reparse points, entries crossing a mount boundary, and (where
    // supported) hard-link/clone duplicates already seen this scan.
    ScanDirListing listDirectory(const QString& dirPath);

private:
    struct Impl;
    std::unique_ptr<Impl> d;
};
