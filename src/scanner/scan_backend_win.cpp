#include "scan_backend.h"

#include <QDir>
#include <QRegularExpression>
#include <array>
#include <iterator>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <type_traits>
#include <vector>
#include <windows.h>
#include <winioctl.h>

// Windows backend: native GetFileInformationByHandleEx enumeration (sizes come
// straight from the directory listing, no per-file stat) and GetDiskFreeSpaceExW
// for volumes. Hard links are counted once: the listing also returns each
// file's 128-bit file ID, and a file ID seen before in this scan is skipped.
// Each worker thread has its own query buffer and the file-ID set is locked per
// shard, so listDirectory() is safe to call concurrently.

namespace {

// A file's 128-bit ID (FILE_ID_128). All hard links to a file share it. NTFS
// fills only the low half (the MFT record number and sequence); ReFS uses all of it.
struct FileId {
    uint64_t low = 0;
    uint64_t high = 0;
    bool operator==(const FileId& o) const { return low == o.low && high == o.high; }
};

uint64_t hashFileId(const FileId& id) {
    // splitmix64 finalizer: NTFS IDs are sequential record numbers, so mix
    // them before they pick a shard and a slot.
    uint64_t x = id.low ^ (id.high * 0x9E3779B97F4A7C15ull);
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

// A set of keys in one flat array (open addressing, linear probing): no
// allocation per key, unlike std::unordered_set's ~70-80 bytes per entry. An
// all-zero key marks an empty slot, so it can't be stored. Not thread-safe.
template <typename Key>
class FlatIdSet {
public:
    // True if `key` wasn't in the set yet. `hash` must be hashFileId() of it.
    bool insert(const Key& key, uint64_t hash) {
        // Kept at most 3/4 full, so probe runs stay short.
        if ((m_count + 1) * 4 > m_slots.size() * 3)
            grow();
        const size_t mask = m_slots.size() - 1;
        for (size_t i = static_cast<size_t>(hash) & mask;; i = (i + 1) & mask) {
            Key& slot = m_slots[i];
            if (slot == Key{}) {
                slot = key;
                ++m_count;
                return true;
            }
            if (slot == key)
                return false;
        }
    }

private:
    void grow() {
        std::vector<Key> old = std::move(m_slots);
        m_slots.assign(old.empty() ? 256 : old.size() * 2, Key{});
        const size_t mask = m_slots.size() - 1;
        for (const Key& key : old) {
            if (key == Key{}) continue;
            size_t i = static_cast<size_t>(hashOf(key)) & mask;
            while (!(m_slots[i] == Key{}))
                i = (i + 1) & mask;
            m_slots[i] = key;
        }
    }

    static uint64_t hashOf(uint64_t low) { return hashFileId({low, 0}); }
    static uint64_t hashOf(const FileId& id) { return hashFileId(id); }

    std::vector<Key> m_slots;   // size is 0 or a power of two
    size_t m_count = 0;
};

// File IDs counted so far, split into shards with a lock each so the worker
// threads rarely wait on each other. The listing doesn't say how many links a
// file has, so every file's ID is kept: about 11-21 bytes per file on NTFS,
// whose IDs fit in 64 bits and go in the narrow table.
class SeenFileIds {
public:
    // True the first time `id` is passed in this scan. `id` must not be zero.
    bool insert(const FileId& id) {
        const uint64_t h = hashFileId(id);
        // The top bits pick the shard and the low bits the slot, so a shard's
        // keys still spread over all of its slots.
        Shard& shard = m_shards[h >> (64 - ShardBits)];
        std::lock_guard<std::mutex> lock(shard.mutex);
        return id.high == 0 ? shard.narrow.insert(id.low, h) : shard.wide.insert(id, h);
    }

private:
    static const int ShardBits = 6;
    struct Shard {
        std::mutex mutex;
        FlatIdSet<uint64_t> narrow;   // NTFS
        FlatIdSet<FileId> wide;       // ReFS
    };
    std::array<Shard, size_t(1) << ShardBits> m_shards;
};

} // namespace

struct ScanBackend::Impl {
    // Set in setRoot(), before the workers start; read-only afterwards.
    // False on volumes without hard links (FAT, exFAT), where file IDs aren't
    // stable and there is nothing to deduplicate.
    bool dedupHardLinks = false;
    SeenFileIds seen;
};

ScanBackend::ScanBackend() : d(std::make_unique<Impl>()) {}
ScanBackend::~ScanBackend() = default;

void ScanBackend::setRoot(const QString& resolvedRoot) {
    // The scan never leaves this volume (mount points are reparse points, which
    // are skipped), so a file ID alone identifies a file.
    d->dedupHardLinks = false;
    wchar_t mountPoint[MAX_PATH + 1];
    DWORD flags = 0;
    if (GetVolumePathNameW(reinterpret_cast<LPCWSTR>(resolvedRoot.utf16()), mountPoint, MAX_PATH + 1)
        && GetVolumeInformationW(mountPoint, nullptr, 0, nullptr, nullptr, &flags, nullptr, 0))
        d->dedupHardLinks = (flags & FILE_SUPPORTS_HARD_LINKS) != 0;
}

QString ScanBackend::normalizeRoot(const QString& path) const {
    QString resolved = QDir::toNativeSeparators(QDir(path).absolutePath());
    if (resolved.length() == 2 && resolved[1] == u':')
        resolved += u'\\';
    return resolved;
}

bool ScanBackend::isDriveRoot(const QString& path) const {
    static const QRegularExpression rx(QStringLiteral("^[A-Za-z]:[/\\\\]?$"));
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

ScanStorageKind ScanBackend::storageKind(const QString& path) const {
    // path -> mount point ("C:\", "\\server\share\") -> volume GUID path
    // ("\\?\Volume{...}\"). Works for drive letters and folder mount points.
    wchar_t mountPoint[MAX_PATH + 1];
    if (!GetVolumePathNameW(reinterpret_cast<LPCWSTR>(path.utf16()), mountPoint, MAX_PATH + 1))
        return ScanStorageKind::Unknown;
    if (GetDriveTypeW(mountPoint) == DRIVE_REMOTE)   // UNC paths and mapped drives
        return ScanStorageKind::Network;
    wchar_t volumeName[MAX_PATH + 1];
    if (!GetVolumeNameForVolumeMountPointW(mountPoint, volumeName, MAX_PATH + 1))
        return ScanStorageKind::Unknown;

    // Opening the volume itself requires no trailing backslash; zero access
    // rights are enough for this query and need no elevation.
    size_t len = wcslen(volumeName);
    if (len > 0 && volumeName[len - 1] == L'\\')
        volumeName[len - 1] = L'\0';
    HANDLE hVolume = CreateFileW(volumeName, 0, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                 nullptr, OPEN_EXISTING, 0, nullptr);
    if (hVolume == INVALID_HANDLE_VALUE)
        return ScanStorageKind::Unknown;

    STORAGE_PROPERTY_QUERY query = {};
    query.PropertyId = StorageDeviceSeekPenaltyProperty;
    query.QueryType = PropertyStandardQuery;
    DEVICE_SEEK_PENALTY_DESCRIPTOR desc = {};
    DWORD bytes = 0;
    BOOL ok = DeviceIoControl(hVolume, IOCTL_STORAGE_QUERY_PROPERTY,
                              &query, sizeof(query), &desc, sizeof(desc), &bytes, nullptr);
    CloseHandle(hVolume);
    // Many USB bridges and some RAID/virtual disks don't answer this query.
    if (!ok || bytes < sizeof(desc))
        return ScanStorageKind::Unknown;
    return desc.IncursSeekPenalty ? ScanStorageKind::Rotational : ScanStorageKind::SolidState;
}

namespace {

// Bytes requested per GetFileInformationByHandleEx call. 256 KB usually returns
// a whole directory in one call. Some SMB servers reject query buffers above
// 64 KB, so a failing first call is retried with the smaller size.
const DWORD LargeQueryBuffer = 256 * 1024;
const DWORD SmallQueryBuffer = 64 * 1024;

// One buffer per worker thread, reused for every directory it lists.
BYTE* queryBuffer() {
    thread_local std::unique_ptr<BYTE[]> buffer(new BYTE[LargeQueryBuffer]);
    return buffer.get();
}

// The listing entry types (FILE_FULL_DIR_INFO, FILE_ID_EXTD_DIR_INFO) share the
// field names used below, so these helpers take either.
template <typename Info>
bool isDotOrDotDot(const Info* info) {
    const DWORD chars = info->FileNameLength / sizeof(WCHAR);
    return (chars == 1 && info->FileName[0] == L'.')
        || (chars == 2 && info->FileName[0] == L'.' && info->FileName[1] == L'.');
}

// Appends the UTF-16 name as UTF-8 straight into `names`, without an
// intermediate QString.
void appendUtf8(QByteArray& names, const WCHAR* name, int chars) {
    if (chars <= 0) return;
    const qsizetype start = names.size();
    names.resize(start + qsizetype(chars) * 3);   // UTF-8 needs at most 3 bytes per UTF-16 unit
    const int written = WideCharToMultiByte(CP_UTF8, 0, name, chars,
                                            names.data() + start, chars * 3, nullptr, nullptr);
    names.resize(start + (written > 0 ? written : 0));   // windows.h defines a max() macro
}

// Adds the "\\?\" prefix, which lifts the MAX_PATH limit and passes the path to
// the filesystem as is (so names ending in a dot or space open too). Scan paths
// are always absolute with backslashes, as the prefix requires.
QString extendedPath(const QString& path) {
    if (path.startsWith(QLatin1String("\\\\?\\")) || path.startsWith(QLatin1String("\\\\.\\")))
        return path;
    if (path.startsWith(QLatin1String("\\\\")))              // \\server\share\...
        return QLatin1String("\\\\?\\UNC\\") + path.mid(2);
    return QLatin1String("\\\\?\\") + path;
}

// True when the directory listing's AllocationSize for a file can't be trusted
// and the file must be asked directly. Files compressed by WOF (the Windows
// Overlay Filter behind CompactOS and `compact /exe`; found on .NET native
// images, Edge and Defender files) keep their data in a hidden stream and leave the main
// stream empty. The listing reports only the main stream, so it says 0 bytes on
// disk, and only an opened file reports the real figure. WOF also hides its
// reparse point from listings, so the files look like plain files.
//
// Every other file with data has a non-zero AllocationSize: at least one
// cluster, or its size rounded up to 8 bytes when it is stored inside its MFT
// record. Sparse files can legitimately take 0, and cloud placeholders
// (OneDrive Files On-Demand) do take 0 and may start downloading if opened.
template <typename Info>
bool listingAllocationUnreliable(const Info* info) {
    const DWORD notStoredLocally = FILE_ATTRIBUTE_SPARSE_FILE | FILE_ATTRIBUTE_OFFLINE
        | FILE_ATTRIBUTE_RECALL_ON_OPEN | FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS;
    return info->AllocationSize.QuadPart == 0 && info->EndOfFile.QuadPart > 0
        && !(info->FileAttributes & notStoredLocally);
}

// Space on disk of `dirPrefix + name`, read from the opened file, or 0 if it
// can't be opened. Opening for attributes only reads no file data.
qint64 openedAllocationSize(const QString& dirPrefix, const WCHAR* name, DWORD chars) {
    std::wstring path(reinterpret_cast<const wchar_t*>(dirPrefix.utf16()), dirPrefix.size());
    path.append(name, chars);
    HANDLE hFile = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES,
                               FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                               nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (hFile == INVALID_HANDLE_VALUE)
        return 0;
    FILE_STANDARD_INFO standard = {};
    const BOOL ok = GetFileInformationByHandleEx(hFile, FileStandardInfo,
                                                 &standard, sizeof(standard));
    CloseHandle(hFile);
    return ok ? static_cast<qint64>(standard.AllocationSize.QuadPart) : 0;
}

// Adds the entries of one GetFileInformationByHandleEx buffer to `listing`.
// `seen` is null when hard links aren't deduplicated (or the listing type has
// no file IDs); otherwise a file whose ID was already counted is left out.
template <typename Info>
void addEntries(const BYTE* buffer, ScanDirListing& listing, const QString& openPath,
                QString& filePrefix, SeenFileIds* seen) {
    const BYTE* p = buffer;
    for (;;) {
        const auto* info = reinterpret_cast<const Info*>(p);
        const DWORD attrs = info->FileAttributes;

        if (!(attrs & FILE_ATTRIBUTE_REPARSE_POINT) && !isDotOrDotDot(info)) {
            bool counted = true;
            if constexpr (std::is_same_v<Info, FILE_ID_EXTD_DIR_INFO>) {
                if (seen && !(attrs & FILE_ATTRIBUTE_DIRECTORY)) {
                    FileId id;
                    static_assert(sizeof(info->FileId) == sizeof(id.low) + sizeof(id.high));
                    std::memcpy(&id.low, info->FileId.Identifier, sizeof(id.low));
                    std::memcpy(&id.high, info->FileId.Identifier + sizeof(id.low), sizeof(id.high));
                    // A zero ID means the filesystem didn't supply one.
                    if (id.low != 0 || id.high != 0)
                        counted = seen->insert(id);
                }
            }

            if (counted) {
                const DWORD nameChars = info->FileNameLength / sizeof(WCHAR);
                const qsizetype nameOffset = listing.names.size();
                appendUtf8(listing.names, info->FileName, static_cast<int>(nameChars));
                if (attrs & FILE_ATTRIBUTE_DIRECTORY) {
                    listing.add(nameOffset, true, 0, 0);
                } else {
                    qint64 allocated = info->AllocationSize.QuadPart;
                    if (listingAllocationUnreliable(info)) {
                        if (filePrefix.isEmpty()) {
                            filePrefix = openPath;
                            if (!filePrefix.endsWith(QLatin1Char('\\')))
                                filePrefix += QLatin1Char('\\');
                        }
                        allocated = openedAllocationSize(filePrefix, info->FileName, nameChars);
                    }
                    listing.add(nameOffset, false, info->EndOfFile.QuadPart, allocated);
                }
            }
        }

        if (info->NextEntryOffset == 0)
            break;
        p += info->NextEntryOffset;
    }
}

} // namespace

// Lists with GetFileInformationByHandleEx: it fills a large buffer with many
// entries per call (fewer kernel calls than FindNextFileW) and reports each
// file's AllocationSize, i.e. its space on disk, next to its size. The few files
// whose listed AllocationSize is wrong (see listingAllocationUnreliable) are
// opened and asked directly.
//
// On volumes with hard links the FileIdExtdDirectoryInfo listing is used, which
// adds each file's ID, so hard links are counted once without opening files.
// A filesystem or server that rejects it gets FileFullDirectoryInfo instead,
// and that directory's files are counted without deduplication.
ScanDirListing ScanBackend::listDirectory(const QString& dirPath) {
    ScanDirListing listing;

    // The same access and sharing FindFirstFileW uses, so the same directories
    // are readable as before. The path goes through extendedPath() so deep
    // folders past the 260-character MAX_PATH limit can be opened too.
    const QString openPath = extendedPath(dirPath);
    HANDLE hDir = CreateFileW(reinterpret_cast<LPCWSTR>(openPath.utf16()),
                              FILE_LIST_DIRECTORY | SYNCHRONIZE,
                              FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                              nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (hDir == INVALID_HANDLE_VALUE) {
        listing.accessible = false;
        return listing;
    }

    // What the first call tries, in order, until one works: the large buffer,
    // then the small one some SMB servers need; with file IDs first when
    // deduplicating. Later calls keep whatever worked.
    struct Attempt { FILE_INFO_BY_HANDLE_CLASS infoClass; DWORD bufferSize; };
    const Attempt withIds[] = {
        {FileIdExtdDirectoryInfo, LargeQueryBuffer}, {FileIdExtdDirectoryInfo, SmallQueryBuffer},
        {FileFullDirectoryInfo, LargeQueryBuffer}, {FileFullDirectoryInfo, SmallQueryBuffer},
    };
    const Attempt withoutIds[] = {
        {FileFullDirectoryInfo, LargeQueryBuffer}, {FileFullDirectoryInfo, SmallQueryBuffer},
    };
    const Attempt* attempts = d->dedupHardLinks ? withIds : withoutIds;
    const size_t attemptCount = d->dedupHardLinks ? std::size(withIds) : std::size(withoutIds);
    size_t attempt = 0;

    BYTE* buffer = queryBuffer();
    bool firstCall = true;
    QString filePrefix;   // openPath plus a backslash, built when first needed

    for (;;) {
        const Attempt& a = attempts[attempt];
        if (!GetFileInformationByHandleEx(hDir, a.infoClass, buffer, a.bufferSize)) {
            const DWORD err = GetLastError();
            if (err == ERROR_NO_MORE_FILES)
                break;
            if (firstCall && attempt + 1 < attemptCount) {
                ++attempt;
                continue;
            }
            // Nothing could be read at all: treat like a failed open.
            if (firstCall)
                listing.accessible = false;
            break;
        }
        firstCall = false;

        if (a.infoClass == FileIdExtdDirectoryInfo)
            addEntries<FILE_ID_EXTD_DIR_INFO>(buffer, listing, openPath, filePrefix, &d->seen);
        else
            addEntries<FILE_FULL_DIR_INFO>(buffer, listing, openPath, filePrefix, nullptr);
    }

    CloseHandle(hDir);
    return listing;
}

// Listings here are not slow per entry the way APFS is (see the macOS
// backend), so there is nothing to prefetch.
std::unique_ptr<ScanPrefetch> ScanBackend::prefetch(const QString&) {
    return nullptr;
}
