#include "scan_backend.h"

#include <QDir>
#include <QFileInfo>
#include <QStorageInfo>

// Generic portable backend (Linux and any platform without a native backend):
// Qt's QDir enumeration. Correct but slower than the native backends — one stat
// per entry. No mount-boundary or inode dedup.

struct ScanBackend::Impl {};

ScanBackend::ScanBackend() : d(std::make_unique<Impl>()) {}
ScanBackend::~ScanBackend() = default;

void ScanBackend::setRoot(const QString&) {}

QString ScanBackend::normalizeRoot(const QString& path) const {
    return QDir(path).absolutePath();
}

bool ScanBackend::isDriveRoot(const QString& path) const {
    return path == QLatin1String("/");
}

ScanDiskSpace ScanBackend::queryDiskSpace(const QString& path) const {
    ScanDiskSpace space;
    QStorageInfo info(path);
    if (info.isValid() && info.isReady()) {
        space.valid = true;
        space.total = info.bytesTotal();
        space.free = info.bytesFree();
    }
    return space;
}

ScanDirListing ScanBackend::listDirectory(const QString& dirPath) {
    ScanDirListing listing;

    QDir dir(dirPath);
    if (!dir.exists() || !dir.isReadable()) {
        listing.accessible = false;
        return listing;
    }

    const QFileInfoList entries = dir.entryInfoList(
        QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
    for (const auto& info : entries) {
        if (info.isSymLink())
            continue;
        ScanDirEntry e;
        e.name = info.fileName();
        e.fullPath = info.absoluteFilePath();
        if (info.isDir()) {
            e.isDir = true;
        } else if (info.isFile()) {
            e.isDir = false;
            e.size = info.size();
        } else {
            continue;
        }
        listing.entries.append(e);
    }
    return listing;
}
