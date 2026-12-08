#pragma once

#include <QtGlobal>

class QWidget;

// Window chrome on macOS: the window's content reaches its top edge and the
// window buttons (close, minimize, zoom) sit inside the app's own toolbar, as
// in Safari, Chrome or Slack. Elsewhere these do nothing.
namespace MacWindow {

// Where the window buttons are, in device-independent pixels from the top-left
// corner of the window: the toolbar beside them should be `height` tall and
// start its content `leftInset` from the left edge. Zero when not in use.
struct TitleBar {
    int height = 0;
    int leftInset = 0;
};

#ifdef Q_OS_MACOS
// Extends the content of top-level `window` under its title bar. Call before
// the window is first shown. Clicks in the title bar area then reach the app,
// which must call startWindowDrag() for those that should move the window.
TitleBar useToolbarTitleBar(QWidget* window);

// Moves `window` with the mouse, from a left-button press the app is handling
// now. Returns false if the button is already up.
bool startWindowDrag(QWidget* window);
#else
inline TitleBar useToolbarTitleBar(QWidget*) {
    return {};
}
inline bool startWindowDrag(QWidget*) {
    return false;
}
#endif

} // namespace MacWindow
