#pragma once

#include <QtGlobal>

class QWidget;

// Window chrome on Windows: the window has no title bar and its content reaches
// the top edge; the app's own toolbar holds the window buttons (see
// CaptionButtons) and moves the window, as in Chrome, Edge or Windows Terminal.
// The rest of the frame stays native: borders, shadow, rounded corners,
// resizing, Snap and the system menu. Elsewhere these do nothing.
namespace WinWindow {

#ifdef Q_OS_WIN
// Takes the title bar off top-level `window`, whose nativeEvent() must pass
// its messages to handleNativeEvent(). Call before the window is first shown.
void removeTitleBar(QWidget* window);

// Handles the messages that shape the frame of a window removeTitleBar() was
// called on. Returns true when `message` (a MSG*) needs nothing more.
bool handleNativeEvent(void* message, qintptr* result);

// The window menu (Restore, Move, Size, Minimize, Close) at the mouse, as a
// right-click on the title bar shows it.
void showSystemMenu(QWidget* window);
#else
inline void removeTitleBar(QWidget*) {}
inline bool handleNativeEvent(void*, qintptr*) {
    return false;
}
inline void showSystemMenu(QWidget*) {}
#endif

} // namespace WinWindow
