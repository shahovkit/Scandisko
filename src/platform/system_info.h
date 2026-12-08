#pragma once

#include <QColor>
#include <QList>
#include <QString>
#include <QStringList>
#include <cstdint>

// Volume list for the drives page, process elevation (Windows "Run as
// administrator") and Full Disk Access (macOS).
namespace SystemInfo {

enum class VolumeKind : std::uint8_t { System, Local, Removable, Network, Optical };

struct Volume {
    QString rootPath;     // "C:/"
    QString name;         // "Local Disk (C:)", "Data (D:)", "/home"
    QString shortName;    // "C:" on Windows, else the name
    QString fileSystem;   // "NTFS"
    VolumeKind kind = VolumeKind::Local;
    qint64 total = 0;
    qint64 free = 0;
};

QList<Volume> volumes();

// "Local Disk (C:)" for a drive root, the folder's name otherwise.
QString displayNameForPath(const QString& path);

// Whether "Restart as administrator" makes sense on this platform.
bool canElevate();
bool isElevated();

// Relaunch this executable elevated with `args`. Returns true when the new
// process started (the caller should then quit); false if the user declined.
bool restartElevated(const QStringList& args);

// What the user can do so scans reach protected folders, if anything.
enum class AccessFix : std::uint8_t {
    None,
    RestartAsAdmin,        // Windows, not elevated
    GrantFullDiskAccess,   // macOS without Full Disk Access: it asks about each
                           // protected folder and hides others (Mail, Safari...)
};
AccessFix accessFix();

// Open System Settings at Privacy & Security > Full Disk Access (macOS only).
void openFullDiskAccessSettings();

// Dark window title bar on Windows 10/11, filled with `caption` on Windows 11;
// no-op elsewhere.
void useDarkTitleBar(void* nativeWindowHandle, const QColor& caption);

} // namespace SystemInfo
