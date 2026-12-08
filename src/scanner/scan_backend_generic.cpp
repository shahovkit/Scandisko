#include "scanner/scan_backend.h"
#include <QByteArrayList>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStorageInfo>
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

// Generic POSIX backend (Linux and any platform without a native backend):
// readdir() plus one fstatat() per file, relative to the open directory, for
// the logical size (st_size) and the space on disk (st_blocks). Folders need no
// stat when the filesystem fills in d_type. No mount-boundary or inode dedup.
// listDirectory() keeps no shared state, so it is safe to call concurrently.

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

ScanStorageKind ScanBackend::storageKind(const QString& path) const {
    QStorageInfo info(path);
    if (!info.isValid()) return ScanStorageKind::Unknown;

    static const QByteArrayList networkFileSystems = {
        "nfs",  "nfs4",      "cifs",       "smb3",        "smbfs", "9p",          "afs",
        "ceph", "glusterfs", "fuse.sshfs", "fuse.rclone", "davfs", "fuse.davfs2",
    };
    if (networkFileSystems.contains(info.fileSystemType())) return ScanStorageKind::Network;

    // Linux exposes the drive type as /sys/class/block/<dev>/queue/rotational.
    // For a partition (sda1) the queue lives on the parent disk (sda). Anywhere
    // else these files don't exist and the answer stays Unknown.
    // Resolve /dev/mapper/... style symlinks to the kernel name (dm-0).
    QString device = QFileInfo(QString::fromLocal8Bit(info.device())).canonicalFilePath();
    QString name = QFileInfo(device).fileName();
    if (name.isEmpty()) return ScanStorageKind::Unknown;
    const QString base = QStringLiteral("/sys/class/block/") + name;
    // QStrings, not the QStringBuilder expressions `base + ...` would be.
    const QString candidates[] = {base + QStringLiteral("/queue/rotational"),
                                  base + QStringLiteral("/../queue/rotational")};
    for (const QString& candidate : candidates) {
        QFile f(candidate);
        if (f.open(QIODevice::ReadOnly)) {
            const QByteArray value = f.readAll().trimmed();
            if (value == "1") return ScanStorageKind::Rotational;
            if (value == "0") return ScanStorageKind::SolidState;
        }
    }
    return ScanStorageKind::Unknown;
}

ScanDirListing ScanBackend::listDirectory(const QString& dirPath) {
    ScanDirListing listing;

    const int fd = open(QFile::encodeName(dirPath).constData(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (fd < 0) {
        listing.accessible = false;
        return listing;
    }
    DIR* dir = fdopendir(fd);   // takes ownership of fd
    if (!dir) {
        close(fd);
        listing.accessible = false;
        return listing;
    }

    while (const struct dirent* de = readdir(dir)) {
        const char* name = de->d_name;
        if (name[0] == '.' && (name[1] == '\0' || (name[1] == '.' && name[2] == '\0'))) continue;

#ifdef DT_UNKNOWN
        // d_type tells folders apart without a stat. Some filesystems leave it
        // DT_UNKNOWN; those entries fall through to the stat below.
        if (de->d_type == DT_DIR) {
            listing.add(QByteArrayView(name), true, 0, 0);
            continue;
        }
        if (de->d_type != DT_REG && de->d_type != DT_UNKNOWN) continue; // symlinks, devices, sockets, fifos
#endif

        // Relative to the open directory: the kernel doesn't re-resolve the
        // full path, and no path string has to be built.
        struct stat st;
        if (fstatat(fd, name, &st, AT_SYMLINK_NOFOLLOW) != 0) continue;
        if (S_ISDIR(st.st_mode))
            listing.add(QByteArrayView(name), true, 0, 0);
        else if (S_ISREG(st.st_mode))
            listing.add(QByteArrayView(name), false, static_cast<qint64>(st.st_size),
                        static_cast<qint64>(st.st_blocks) * 512); // st_blocks counts 512-byte units
    }

    closedir(dir);
    return listing;
}

// Listings here are not slow per entry the way APFS is (see the macOS
// backend), so there is nothing to prefetch.
std::unique_ptr<ScanPrefetch> ScanBackend::prefetch(const QString&) {
    return nullptr;
}
