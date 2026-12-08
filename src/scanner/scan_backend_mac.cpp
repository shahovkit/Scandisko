#include "scan_backend.h"

#include <QDir>
#include <QMutex>
#include <QSet>
#include <QPair>
#include <algorithm>
#include <atomic>
#include <memory>
#include <utility>
#include <vector>

#include <sys/attr.h>
#include <sys/vnode.h>   // VDIR, VREG, VLNK
#include <sys/stat.h>
#include <sys/mount.h>   // statfs
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <cstring>
#include <cstdio>
#include <cerrno>

// macOS backend: getattrlistbulk enumeration (name, type, sizes, link count and
// file ID in one syscall, the closest analog to Windows' FIND_FIRST_EX_LARGE_FETCH),
// statfs for volume space, and a mount boundary so "/" stays on its own volume.
// Anything with more than one link is counted once, by (devid, fileid).
//
// Mount points are recognized by ATTR_DIR_MOUNTSTATUS, not by device ID: the
// listing reports a mount point with its parent's device, and on APFS the System
// and Data volumes of a volume group share one st_dev anyway. Without this check,
// scanning "/" walked the whole Data volume twice: once through the firmlinks
// (/Users, /Applications, /Library...) and again through /System/Volumes/Data.
//
// Most of a listing's time goes to reading each entry's inode record. In a
// folder of 100,000+ entries (browser and Electron caches) one thread does all
// of that, for 3-9 s, and the rest of the scan finishes long before. prefetch()
// lets every worker read those records first, in inode order.

struct ScanBackend::Impl {
    dev_t rootDev = 0;
    bool rootDevValid = false;
    // listDirectory() runs on several worker threads at once; seenMutex guards
    // the dedup set. rootDev* are written once in setRoot() before workers start.
    QMutex seenMutex;
    // (devid, fileid) of counted objects with more than one link. Only those can
    // be reached twice, so ordinary files never take the lock.
    QSet<QPair<quint32, quint64>> seen;

    // True the first time a multiply-linked object is reached in this scan.
    bool firstSighting(dev_t devid, uint64_t fileid) {
        const QPair<quint32, quint64> key(static_cast<quint32>(devid), fileid);
        QMutexLocker lock(&seenMutex);
        const qsizetype before = seen.size();
        seen.insert(key);
        return seen.size() != before;
    }
};

ScanBackend::ScanBackend() : d(std::make_unique<Impl>()) {}
ScanBackend::~ScanBackend() = default;

QString ScanBackend::normalizeRoot(const QString& path) const {
    return QDir(path).absolutePath();
}

bool ScanBackend::isDriveRoot(const QString& path) const {
    if (path == QLatin1String("/"))
        return true;
    // A mounted volume root: /Volumes/<Name> with nothing deeper.
    const QString prefix = QStringLiteral("/Volumes/");
    if (path.startsWith(prefix)) {
        QString rest = path.mid(prefix.length());
        if (rest.endsWith(u'/')) rest.chop(1);
        return !rest.isEmpty() && !rest.contains(u'/');
    }
    return false;
}

ScanDiskSpace ScanBackend::queryDiskSpace(const QString& path) const {
    ScanDiskSpace space;
    struct statfs st;
    if (statfs(path.toUtf8().constData(), &st) == 0) {
        space.valid = true;
        space.total = static_cast<qint64>(st.f_blocks) * st.f_bsize;
        space.free  = static_cast<qint64>(st.f_bfree)  * st.f_bsize;
    }
    return space;
}

ScanStorageKind ScanBackend::storageKind(const QString& path) const {
    struct statfs st;
    if (statfs(path.toUtf8().constData(), &st) != 0)
        return ScanStorageKind::Unknown;
    if (!(st.f_flags & MNT_LOCAL))                  // smbfs, nfs, afpfs, webdav...
        return ScanStorageKind::Network;
    // The drive type itself would need IOKit. Volumes of the boot container
    // (/, /System/Volumes/Data, ...) are SSDs on all current Macs; anything
    // under /Volumes may be an external hard disk (e.g. a Time Machine drive).
    if (QString::fromUtf8(st.f_mntonname).startsWith(QLatin1String("/Volumes/")))
        return ScanStorageKind::Unknown;
    return ScanStorageKind::SolidState;
}

void ScanBackend::setRoot(const QString& resolvedRoot) {
    struct stat st;
    if (stat(resolvedRoot.toUtf8().constData(), &st) == 0) {
        d->rootDev = st.st_dev;
        d->rootDevValid = true;
    }
}

ScanDirListing ScanBackend::listDirectory(const QString& dirPath) {
    ScanDirListing listing;

    int dirfd = open(dirPath.toUtf8().constData(), O_RDONLY | O_DIRECTORY, 0);
    if (dirfd < 0) {
        int e = errno;
        fprintf(stderr, "[scan] open() failed: %s — errno=%d (%s)  uid=%d euid=%d\n",
                dirPath.toUtf8().constData(), e, strerror(e),
                static_cast<int>(getuid()), static_cast<int>(geteuid()));
        listing.accessible = false;
        return listing;
    }

    struct attrlist al;
    memset(&al, 0, sizeof(al));
    al.bitmapcount = ATTR_BIT_MAP_COUNT;
    al.commonattr  = ATTR_CMN_RETURNED_ATTRS | ATTR_CMN_ERROR | ATTR_CMN_NAME
                   | ATTR_CMN_DEVID | ATTR_CMN_OBJTYPE | ATTR_CMN_FILEID;
    // Link count: 1 for ordinary folders; more for HFS+ directory hard links
    // (Time Machine backups on HFS+), which must be listed once. Entry count:
    // a hint for prefetch(), see ScanDirEntry::entryCount.
    al.dirattr     = ATTR_DIR_LINKCOUNT | ATTR_DIR_ENTRYCOUNT | ATTR_DIR_MOUNTSTATUS;
    // ATTR_FILE_TOTALSIZE: logical bytes of all forks (Finder "size").
    // ATTR_FILE_ALLOCSIZE: physical bytes on disk of all forks; matches `du` and
    // Finder "size on disk", and counts sparse files (e.g. VM disk images) by what
    // they actually occupy.
    al.fileattr    = ATTR_FILE_LINKCOUNT | ATTR_FILE_TOTALSIZE | ATTR_FILE_ALLOCSIZE;

    // One buffer per worker thread, reused for every directory. Kept off the
    // stack: secondary threads on macOS get only 512 KB of stack by default.
    static const size_t BufSize = 256 * 1024;
    thread_local std::unique_ptr<char[]> bufHolder(new char[BufSize]);
    char* buf = bufHolder.get();

    // Fields are packed on 4-byte boundaries, so 8-byte values may be misaligned:
    // copy them out rather than dereferencing a cast pointer.
    auto take = [](const char*& field, auto& value) {
        memcpy(&value, field, sizeof(value));
        field += sizeof(value);
    };

    for (;;) {
        int count = getattrlistbulk(dirfd, &al, buf, BufSize, 0);
        if (count <= 0)
            break;   // 0 == done, -1 == error (treat remainder as unreadable)

        const char* entry = buf;
        for (int i = 0; i < count; ++i) {
            const char* field = entry;
            uint32_t length = 0;
            take(field, length);
            entry += length;

            // Only the attributes listed in `returned` are present, in the order
            // of their bits: common, then directory, then file attributes.
            attribute_set_t returned;
            take(field, returned);

            uint32_t err = 0;
            if (returned.commonattr & ATTR_CMN_ERROR)
                take(field, err);

            const char* namePtr = nullptr;
            if (returned.commonattr & ATTR_CMN_NAME) {
                attrreference_t ref;
                memcpy(&ref, field, sizeof(ref));
                namePtr = field + ref.attr_dataoffset;
                field += sizeof(ref);
            }

            dev_t devid = 0;
            if (returned.commonattr & ATTR_CMN_DEVID)
                take(field, devid);

            fsobj_type_t objtype = VNON;
            if (returned.commonattr & ATTR_CMN_OBJTYPE)
                take(field, objtype);

            uint64_t fileid = 0;
            if (returned.commonattr & ATTR_CMN_FILEID)
                take(field, fileid);

            uint32_t linkCount = 1;
            if (returned.dirattr & ATTR_DIR_LINKCOUNT)
                take(field, linkCount);

            uint32_t entryCount = UnknownEntryCount;
            if (returned.dirattr & ATTR_DIR_ENTRYCOUNT)
                take(field, entryCount);

            uint32_t mountStatus = 0;
            if (returned.dirattr & ATTR_DIR_MOUNTSTATUS)
                take(field, mountStatus);

            if (returned.fileattr & ATTR_FILE_LINKCOUNT)
                take(field, linkCount);

            off_t totalsize = 0;
            if (returned.fileattr & ATTR_FILE_TOTALSIZE)
                take(field, totalsize);

            off_t allocsize = 0;
            if (returned.fileattr & ATTR_FILE_ALLOCSIZE)
                take(field, allocsize);

            // Skip entries we couldn't read, and anything that isn't a plain
            // file or directory (symlinks, devices, sockets...).
            if (err != 0 || !namePtr)
                continue;
            if (objtype != VDIR && objtype != VREG)
                continue;

            // Mount boundary: another volume is mounted here (or the entry is on
            // another device), so don't descend.
            if (objtype == VDIR && (mountStatus & DIR_MNTSTATUS_MNTPOINT))
                continue;
            if (d->rootDevValid && devid != d->rootDev)
                continue;

            // Hard links: count each file, and list each directory, once.
            if (linkCount > 1 && !d->firstSighting(devid, fileid))
                continue;

            // Names arrive as UTF-8, the format the tree stores: copy, don't convert.
            const QByteArrayView name(namePtr);

            if (objtype == VDIR) {
                listing.add(name, true, 0, 0);
                listing.entries.back().entryCount = entryCount;
            } else
                listing.add(name, false, static_cast<qint64>(totalsize),
                            static_cast<qint64>(allocsize));
        }
    }

    close(dirfd);
    return listing;
}

namespace {

// Reads the inode record of every file in a directory, spread over the threads
// that call runChunk(). The names come from readdir(), which reads only the
// directory's own records, and are visited in inode order, which is the order
// of the records on disk.
class MacPrefetch : public ScanPrefetch {
public:
    static std::unique_ptr<ScanPrefetch> start(const QString& dirPath) {
        DIR* dir = opendir(dirPath.toUtf8().constData());
        if (!dir)
            return nullptr;
        std::unique_ptr<MacPrefetch> p(new MacPrefetch(dir));
        while (const struct dirent* e = readdir(dir)) {
            if (e->d_type != DT_REG)   // folders get listed anyway
                continue;
            p->m_files.emplace_back(e->d_ino, static_cast<uint32_t>(p->m_names.size()));
            p->m_names.append(e->d_name, e->d_namlen);
            p->m_names.append('\0');
        }
        std::sort(p->m_files.begin(), p->m_files.end());
        return p;
    }

    ~MacPrefetch() override { closedir(m_dir); }

    bool runChunk() override {
        const size_t begin = m_next.fetch_add(ChunkSize, std::memory_order_relaxed);
        if (begin >= m_files.size())
            return false;
        const size_t end = std::min(m_files.size(), begin + ChunkSize);
        const int fd = dirfd(m_dir);
        for (size_t i = begin; i < end; ++i) {
            struct stat st;
            fstatat(fd, m_names.constData() + m_files[i].second, &st, AT_SYMLINK_NOFOLLOW);
        }
        return true;
    }

private:
    static const size_t ChunkSize = 256;

    explicit MacPrefetch(DIR* dir) : m_dir(dir) {}

    DIR* m_dir;
    QByteArray m_names;                                    // NUL-terminated names
    std::vector<std::pair<uint64_t, uint32_t>> m_files;    // (inode, offset in m_names)
    std::atomic<size_t> m_next{0};
};

} // namespace

std::unique_ptr<ScanPrefetch> ScanBackend::prefetch(const QString& dirPath) {
    return MacPrefetch::start(dirPath);
}
