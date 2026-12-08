#pragma once

#include <QString>
#include <cstdint>

// Deleting files and folders the way the system file manager does.
namespace FileOps {

enum class Result : std::uint8_t {
    Done,        // the item is gone (or in the Recycle Bin / Trash)
    Cancelled,   // the user cancelled a system dialog
    Failed,      // could not be removed, and no system dialog said why
};

// Move `path` to the Recycle Bin / Trash without asking. On Windows this is
// Explorer's own operation: when the item can't be recycled (too big for the
// Recycle Bin, no room on that drive...), Windows itself asks whether to
// delete it permanently instead. `ownerWindow` is a native window handle
// (WId) for the system dialogs; may be 0.
Result moveToTrash(const QString& path, quintptr ownerWindow);

// Delete `path` permanently. The caller asks the user first.
Result deletePermanently(const QString& path, quintptr ownerWindow);

} // namespace FileOps
