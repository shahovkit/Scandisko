#include "scan_backend.h"

#include <QDir>
#include <QRegularExpression>
#include <windows.h>

// Windows backend: native FindFirstFileExW enumeration (sizes come straight from
// the directory listing, no per-file stat) and GetDiskFreeSpaceExW for volumes.

struct ScanBackend::Impl {};

ScanBackend::ScanBackend() : d(std::make_unique<Impl>()) {}
ScanBackend::~ScanBackend() = default;

void ScanBackend::setRoot(const QString&) {}

QString ScanBackend::normalizeRoot(const QString& path) const {
    QString resolved = QDir::toNativeSeparators(QDir(path).absolutePath());
    if (resolved.length() == 2 && resolved[1] == ':')
        resolved += '\\';
    return resolved;
}

bool ScanBackend::isDriveRoot(const QString& path) const {
    static QRegularExpression rx("^[A-Za-z]:[/\\\\]?$");
    return rx.match(path).hasMatch();
}

ScanDiskSpace ScanBackend::queryDiskSpace(const QString& path) const {
    ScanDiskSpace space;
    ULARGE_INTEGER freeBytesAvailable, totalBytes, totalFreeBytes;
    if (GetDiskFreeSpaceExW(
            reinterpret_cast<LPCWSTR>(path.utf16()),
            &freeBytesAvailable, &totalBytes, &totalFreeBytes)) {
        space.valid = true;
        space.total = static_cast<qint64>(totalBytes.QuadPart);
        space.free = static_cast<qint64>(totalFreeBytes.QuadPart);
    }
    return space;
}

ScanDirListing ScanBackend::listDirectory(const QString& dirPath) {
    ScanDirListing listing;

    QString basePath = dirPath;
    if (!basePath.endsWith('\\')) basePath += '\\';
    QString searchPath = basePath + '*';

    WIN32_FIND_DATAW findData;
    HANDLE hFind = FindFirstFileExW(
        reinterpret_cast<LPCWSTR>(searchPath.utf16()),
        FindExInfoBasic,
        &findData,
        FindExSearchNameMatch,
        nullptr,
        FIND_FIRST_EX_LARGE_FETCH
    );

    if (hFind == INVALID_HANDLE_VALUE) {
        listing.accessible = false;
        return listing;
    }

    do {
        QString name = QString::fromWCharArray(findData.cFileName);
        if (name == QLatin1String(".") || name == QLatin1String(".."))
            continue;

        DWORD attrs = findData.dwFileAttributes;
        if (attrs & FILE_ATTRIBUTE_REPARSE_POINT)
            continue;

        ScanDirEntry entry;
        entry.name = name;
        entry.fullPath = basePath + name;

        if (attrs & FILE_ATTRIBUTE_DIRECTORY) {
            entry.isDir = true;
        } else {
            entry.isDir = false;
            entry.size = (static_cast<qint64>(findData.nFileSizeHigh) << 32)
                       | findData.nFileSizeLow;
        }
        listing.entries.append(entry);
    } while (FindNextFileW(hFind, &findData));

    FindClose(hFind);
    return listing;
}
