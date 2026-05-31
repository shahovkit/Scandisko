#include "scan_backend.h"

#include <QDir>
#include <QSet>
#include <QPair>

#include <sys/attr.h>
#include <sys/vnode.h>   // VDIR, VREG, VLNK
#include <sys/stat.h>
#include <sys/mount.h>   // statfs
#include <unistd.h>
#include <fcntl.h>
#include <cstring>
#include <cstdio>
#include <cerrno>

// macOS backend: getattrlistbulk enumeration (name + type + size + inode + devid
// in one syscall, the closest analog to Windows' FIND_FIRST_EX_LARGE_FETCH),
// statfs for volume space, st_dev mount-boundary enforcement so "/" does not
// descend into other volumes/firmlinks, and (dev, inode) dedup so hard links and
// APFS clones are counted once.

struct ScanBackend::Impl {
    dev_t rootDev = 0;
    bool rootDevValid = false;
    QSet<QPair<quint32, quint64>> seen;   // (devid, fileid) of counted files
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
        if (rest.endsWith('/')) rest.chop(1);
        return !rest.isEmpty() && !rest.contains('/');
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
                (int)getuid(), (int)geteuid());
        listing.accessible = false;
        return listing;
    }

    struct attrlist al;
    memset(&al, 0, sizeof(al));
    al.bitmapcount = ATTR_BIT_MAP_COUNT;
    al.commonattr  = ATTR_CMN_RETURNED_ATTRS | ATTR_CMN_ERROR | ATTR_CMN_NAME
                   | ATTR_CMN_DEVID | ATTR_CMN_OBJTYPE | ATTR_CMN_FILEID;
    al.fileattr    = ATTR_FILE_ALLOCSIZE;   // physical bytes on disk (all forks);
                                            // matches `du`/Finder "size on disk" and
                                            // correctly counts sparse files (e.g. VM
                                            // disk images) by what they actually occupy

    QString base = dirPath;
    if (!base.endsWith('/')) base += '/';

    char buf[256 * 1024];
    for (;;) {
        int count = getattrlistbulk(dirfd, &al, buf, sizeof(buf), 0);
        if (count <= 0)
            break;   // 0 == done, -1 == error (treat remainder as unreadable)

        char* entry = buf;
        for (int i = 0; i < count; ++i) {
            char* field = entry;
            uint32_t length = *reinterpret_cast<uint32_t*>(field);
            field += sizeof(uint32_t);

            attribute_set_t returned = *reinterpret_cast<attribute_set_t*>(field);
            field += sizeof(attribute_set_t);

            uint32_t err = 0;
            if (returned.commonattr & ATTR_CMN_ERROR) {
                err = *reinterpret_cast<uint32_t*>(field);
                field += sizeof(uint32_t);
            }

            const char* namePtr = nullptr;
            if (returned.commonattr & ATTR_CMN_NAME) {
                attrreference_t ref = *reinterpret_cast<attrreference_t*>(field);
                namePtr = field + ref.attr_dataoffset;
                field += sizeof(attrreference_t);
            }

            dev_t devid = 0;
            if (returned.commonattr & ATTR_CMN_DEVID) {
                devid = *reinterpret_cast<dev_t*>(field);
                field += sizeof(dev_t);
            }

            fsobj_type_t objtype = VNON;
            if (returned.commonattr & ATTR_CMN_OBJTYPE) {
                objtype = *reinterpret_cast<fsobj_type_t*>(field);
                field += sizeof(fsobj_type_t);
            }

            uint64_t fileid = 0;
            if (returned.commonattr & ATTR_CMN_FILEID) {
                fileid = *reinterpret_cast<uint64_t*>(field);
                field += sizeof(uint64_t);
            }

            off_t allocsize = 0;
            if (returned.fileattr & ATTR_FILE_ALLOCSIZE) {
                allocsize = *reinterpret_cast<off_t*>(field);
                field += sizeof(off_t);
            }

            entry += length;

            // Skip entries we couldn't read, and anything that isn't a plain
            // file or directory (symlinks, devices, sockets...).
            if (err != 0 || !namePtr)
                continue;
            if (objtype != VDIR && objtype != VREG)
                continue;

            // Mount boundary: a different device means a separate volume or a
            // firmlink — don't cross it.
            if (d->rootDevValid && devid != d->rootDev)
                continue;

            ScanDirEntry e;
            e.name = QString::fromUtf8(namePtr);
            e.fullPath = base + e.name;

            if (objtype == VDIR) {
                e.isDir = true;
            } else {
                // Dedup hard links / clones: count each physical file once.
                QPair<quint32, quint64> key(static_cast<quint32>(devid), fileid);
                if (d->seen.contains(key))
                    continue;
                d->seen.insert(key);
                e.isDir = false;
                e.size = static_cast<qint64>(allocsize);
            }
            listing.entries.append(e);
        }
    }

    close(dirfd);
    return listing;
}
