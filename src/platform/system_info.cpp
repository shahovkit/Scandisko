#include "platform/system_info.h"
#include "i18n/strings.h"
#include <QByteArray>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QSet>
#include <QStorageInfo>
#include <algorithm>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <dwmapi.h>
#include <shellapi.h>
#endif

#ifdef Q_OS_MACOS
#include <QDesktopServices>
#include <QFile>
#include <QUrl>
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>
#endif

namespace SystemInfo {

namespace {

// Pseudo / virtual filesystems that don't represent a real storage device the
// user would want to scan. QStorageInfo lists these alongside real volumes.
bool isVirtualVolume(const QStorageInfo& vol) {
    static const QSet<QByteArray> kVirtualTypes = {
        "devfs",       "devtmpfs", "tmpfs",    "ramfs",      "autofs",   "auto",   "proc",
        "sysfs",       "cgroup",   "cgroup2",  "overlay",    "squashfs", "mqueue", "debugfs",
        "tracefs",     "fusectl",  "configfs", "securityfs", "pstore",   "bpf",    "nsfs",
        "binfmt_misc", "fdescfs",  "procfs",   "kernfs",     "map",      "nullfs"};
    return kVirtualTypes.contains(vol.fileSystemType().toLower());
}

QString driveLetter(const QString& rootPath) {
#ifdef Q_OS_WIN
    if (rootPath.size() >= 2 && rootPath.at(1) == u':') return rootPath.left(2).toUpper();
#else
    Q_UNUSED(rootPath);
#endif
    return {};
}

#ifdef Q_OS_MACOS
// macOS never prompts for Full Disk Access, so trying to open a file only it
// unlocks tells whether the app has it, without showing a dialog. The user's
// privacy database is such a file on every Mac; Safari's folder is a fallback.
bool hasFullDiskAccess() {
    const QString home = QDir::homePath();
    const QString probes[] = {
        home + QStringLiteral("/Library/Application Support/com.apple.TCC/TCC.db"),
        home + QStringLiteral("/Library/Safari"),
    };
    for (const QString& path : probes) {
        const int fd = open(QFile::encodeName(path).constData(), O_RDONLY);
        if (fd >= 0) {
            close(fd);
            return true;
        }
        if (errno == EPERM)   // what the privacy check answers
            return false;
        // Missing or otherwise unreadable: this probe tells nothing.
    }
    return true;   // nothing to judge by: don't nag
}
#endif

VolumeKind kindOf(const QStorageInfo& vol) {
#ifdef Q_OS_WIN
    const QString root = QDir::toNativeSeparators(vol.rootPath());
    const QString sysDrive = qEnvironmentVariable("SystemDrive", QStringLiteral("C:"));
    if (root.startsWith(sysDrive, Qt::CaseInsensitive)) return VolumeKind::System;
    switch (GetDriveTypeW(reinterpret_cast<LPCWSTR>(root.utf16()))) {
    case DRIVE_REMOVABLE: return VolumeKind::Removable;
    case DRIVE_REMOTE: return VolumeKind::Network;
    case DRIVE_CDROM: return VolumeKind::Optical;
    default: return VolumeKind::Local;
    }
#else
    if (vol.isRoot()) return VolumeKind::System;
    const QString root = vol.rootPath();
    if (root.startsWith(QLatin1String("/Volumes/")) || root.startsWith(QLatin1String("/media/"))
        || root.startsWith(QLatin1String("/run/media/")))
        return VolumeKind::Removable;
    const QByteArray fs = vol.fileSystemType().toLower();
    if (fs.startsWith("nfs") || fs == "smbfs" || fs == "cifs" || fs == "afpfs" || fs == "webdav")
        return VolumeKind::Network;
    return VolumeKind::Local;
#endif
}

QString volumeName(const QStorageInfo& vol) {
    const QString root = vol.rootPath();
    const QString letter = driveLetter(root);
    if (!letter.isEmpty()) {
        QString label = vol.name();
        if (label.isEmpty()) label = Strings::instance().t("drives.local_disk");
        return QStringLiteral("%1 (%2)").arg(label, letter);
    }
    QString name = vol.displayName();
    return name.isEmpty() ? root : name;
}

} // namespace

QList<Volume> volumes() {
    QList<Volume> list;
    const QList<QStorageInfo> mounted = QStorageInfo::mountedVolumes();
    for (const QStorageInfo& vol : mounted) {
        if (!vol.isValid() || !vol.isReady() || vol.bytesTotal() <= 0) continue;
        if (isVirtualVolume(vol)) continue;
        Volume v;
        v.rootPath = vol.rootPath();
        v.name = volumeName(vol);
        v.shortName = driveLetter(v.rootPath);
        if (v.shortName.isEmpty()) v.shortName = v.name;
        v.fileSystem = QString::fromLatin1(vol.fileSystemType()).toUpper();
        v.kind = kindOf(vol);
        v.total = vol.bytesTotal();
        v.free = vol.bytesAvailable();
        list.append(v);
    }
    std::sort(list.begin(), list.end(), [](const Volume& a, const Volume& b) {
        if ((a.kind == VolumeKind::System) != (b.kind == VolumeKind::System))
            return a.kind == VolumeKind::System;
        return a.rootPath.localeAwareCompare(b.rootPath) < 0;
    });
    return list;
}

QString displayNameForPath(const QString& path) {
    QStorageInfo vol(path);
    const QString clean = QDir::cleanPath(QDir::fromNativeSeparators(path));
    if (vol.isValid() && QDir::cleanPath(vol.rootPath()) == clean) return volumeName(vol);
    const QString name = QFileInfo(clean).fileName();
    return name.isEmpty() ? QDir::toNativeSeparators(path) : name;
}

bool canElevate() {
#ifdef Q_OS_WIN
    return true;
#else
    return false;
#endif
}

bool isElevated() {
#ifdef Q_OS_WIN
    static const bool elevated = [] {
        HANDLE token = nullptr;
        if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
        TOKEN_ELEVATION elevation{};
        DWORD size = 0;
        const bool ok = GetTokenInformation(token, TokenElevation, &elevation, sizeof(elevation), &size);
        CloseHandle(token);
        return ok && elevation.TokenIsElevated != 0;
    }();
    return elevated;
#else
    return false;
#endif
}

bool restartElevated(const QStringList& args) {
#ifdef Q_OS_WIN
    QStringList quoted;
    for (QString a : args) {
        // Quote each argument; a trailing backslash would escape the quote.
        if (a.endsWith(u'\\')) a.append(u'\\');
        quoted << u'"' + a + u'"';
    }
    const QString exe = QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
    const QString params = quoted.join(u' ');

    SHELLEXECUTEINFOW info{};
    info.cbSize = sizeof(info);
    info.fMask = SEE_MASK_DEFAULT;
    info.lpVerb = L"runas";
    info.lpFile = reinterpret_cast<LPCWSTR>(exe.utf16());
    info.lpParameters = reinterpret_cast<LPCWSTR>(params.utf16());
    info.nShow = SW_SHOWNORMAL;
    return ShellExecuteExW(&info) != FALSE;
#else
    Q_UNUSED(args);
    return false;
#endif
}

AccessFix accessFix() {
#ifdef Q_OS_MACOS
    return hasFullDiskAccess() ? AccessFix::None : AccessFix::GrantFullDiskAccess;
#else
    return canElevate() && !isElevated() ? AccessFix::RestartAsAdmin : AccessFix::None;
#endif
}

void openFullDiskAccessSettings() {
#ifdef Q_OS_MACOS
    QDesktopServices::openUrl(
        QUrl(QStringLiteral("x-apple.systempreferences:com.apple.preference.security?Privacy_AllFiles")));
#endif
}

void useDarkTitleBar(void* nativeWindowHandle, const QColor& caption) {
#ifdef Q_OS_WIN
    const BOOL dark = TRUE;
    // DWMWA_USE_IMMERSIVE_DARK_MODE: 20 on Windows 11 / 10 20H1+, 19 before that.
    HWND hwnd = reinterpret_cast<HWND>(nativeWindowHandle);
    if (FAILED(DwmSetWindowAttribute(hwnd, 20, &dark, sizeof(dark))))
        DwmSetWindowAttribute(hwnd, 19, &dark, sizeof(dark));
    // Title bar fill to match the toolbar (Windows 11 only; ignored elsewhere).
    const COLORREF fill = RGB(caption.red(), caption.green(), caption.blue());
    DwmSetWindowAttribute(hwnd, 35 /* DWMWA_CAPTION_COLOR */, &fill, sizeof(fill));
#else
    Q_UNUSED(nativeWindowHandle);
    Q_UNUSED(caption);
#endif
}

} // namespace SystemInfo
