#include "platform/file_ops.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shellapi.h>
#include <shobjidl.h>
#endif

namespace FileOps {

namespace {

bool exists(const QString& path) {
    // Also true for a broken link, which is still something to delete.
    QFileInfo info(path);
    return info.exists() || info.isSymLink();
}

#ifdef Q_OS_WIN
// Runs one IFileOperation delete, the engine Explorer uses, so the system's
// own progress, error and "can't recycle" dialogs appear as they would there.
Result shellDelete(const QString& path, quintptr ownerWindow, bool recycle) {
    // Already gone (removed outside the app since the scan): nothing to do,
    // and the shell couldn't even make an item for it.
    if (!exists(path)) return Result::Done;

    // COINIT is a plain (signed) enum; OR-ing its flags is the documented use.
    const HRESULT init = CoInitializeEx(
        nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE); // NOLINT(bugprone-signed-bitwise)
    const bool uninit = SUCCEEDED(init);   // S_OK or S_FALSE: balance it; RPC_E_CHANGED_MODE: don't

    Result result = Result::Failed;
    IFileOperation* op = nullptr;
    IShellItem* item = nullptr;
    const QString native = QDir::toNativeSeparators(QFileInfo(path).absoluteFilePath());

    if (SUCCEEDED(CoCreateInstance(CLSID_FileOperation, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&op)))) {
        DWORD flags = FOF_NOCONFIRMATION       // no "Are you sure?" from the shell
            | FOF_NOCONFIRMMKDIR;
        if (recycle) {
            // To the Recycle Bin; when that isn't possible the shell warns that
            // the item will be destroyed and lets the user choose. This flag
            // partially overrides FOF_NOCONFIRMATION for exactly that case.
            flags |= FOF_ALLOWUNDO | FOFX_RECYCLEONDELETE | FOF_WANTNUKEWARNING;
        }
        op->SetOperationFlags(flags);
        if (ownerWindow) op->SetOwnerWindow(reinterpret_cast<HWND>(ownerWindow));

        if (SUCCEEDED(SHCreateItemFromParsingName(reinterpret_cast<LPCWSTR>(native.utf16()), nullptr,
                                                  IID_PPV_ARGS(&item)))
            && SUCCEEDED(op->DeleteItem(item, nullptr))) {
            const HRESULT hr = op->PerformOperations();
            BOOL aborted = FALSE;
            op->GetAnyOperationsAborted(&aborted);
            if (!exists(path))
                result = Result::Done;
            else if (aborted || hr == HRESULT_FROM_WIN32(ERROR_CANCELLED))
                result = Result::Cancelled;   // the user answered a system dialog
            else
                result = Result::Failed;
        }
    }

    if (item) item->Release();
    if (op) op->Release();
    if (uninit) CoUninitialize();
    // Vanished while the shell was setting up: still gone, as asked.
    if (result == Result::Failed && !exists(path)) result = Result::Done;
    return result;
}
#endif

} // namespace

Result moveToTrash(const QString& path, quintptr ownerWindow) {
#ifdef Q_OS_WIN
    return shellDelete(path, ownerWindow, true);
#else
    Q_UNUSED(ownerWindow);
    if (QFile::moveToTrash(path)) return Result::Done;
    return exists(path) ? Result::Failed : Result::Done;
#endif
}

Result deletePermanently(const QString& path, quintptr ownerWindow) {
#ifdef Q_OS_WIN
    return shellDelete(path, ownerWindow, false);
#else
    Q_UNUSED(ownerWindow);
    const QFileInfo info(path);
    const bool ok =
        (info.isDir() && !info.isSymLink()) ? QDir(path).removeRecursively() : QFile::remove(path);
    if (ok || !exists(path)) return Result::Done;
    return Result::Failed;
#endif
}

} // namespace FileOps
