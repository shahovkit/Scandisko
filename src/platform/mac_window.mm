#include "platform/mac_window.h"
#include <QWidget>
#import <AppKit/AppKit.h>

// Qt's Qt::ExpandedClientAreaHint makes the content view fill the whole window
// (NSWindowStyleMaskFullSizeContentView) and Qt::NoTitleBarBackgroundHint makes
// the title bar transparent. An empty NSToolbar in the compact unified style
// then makes AppKit draw a taller title bar with the window buttons centered
// in it, and keep them there when the window changes; Electron's "hiddenInset"
// title bar works the same way. The app draws its own toolbar underneath.

namespace {

NSWindow* nsWindow(QWidget* window) {
    // No ARC here, so a plain cast (a __bridge cast would only draw a warning).
    NSView* view = reinterpret_cast<NSView*>(window->winId());
    return view.window;
}

// The latest left mouse-down, for startWindowDrag(). AppKit starts a window
// drag from the mouse-down event, but Qt hands the press to widgets later,
// once AppKit has moved on to the next event (with a trackpad often a
// pressure event), so QWindow::startSystemMove() would mostly refuse.
NSEvent* lastMouseDown = nil;

void watchMouseDowns() {
    static id monitor = nil;
    if (monitor) return;
    monitor = [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskLeftMouseDown
                                                    handler:^NSEvent*(NSEvent* event) {
                                                        [lastMouseDown release];
                                                        lastMouseDown = [event retain];
                                                        return event;
                                                    }];
    [monitor retain];
}

} // namespace

MacWindow::TitleBar MacWindow::useToolbarTitleBar(QWidget* window) {
    // Flags first: changing them later recreates the native window.
    window->setWindowFlag(Qt::ExpandedClientAreaHint);
    window->setWindowFlag(Qt::NoTitleBarBackgroundHint);
    // Qt would otherwise push the content below the title bar again.
    window->setAttribute(Qt::WA_ContentsMarginsRespectsSafeArea, false);

    TitleBar t;
    NSWindow* w = nsWindow(window);
    if (!w) return t;
    // The title stays set for the Window menu, Mission Control and the Dock.
    w.titleVisibility = NSWindowTitleHidden;
    w.titlebarSeparatorStyle = NSTitlebarSeparatorStyleNone;
    NSToolbar* toolbar = [[NSToolbar alloc] initWithIdentifier:@"ScandiskoTitleBar"];
    w.toolbar = toolbar;
    [toolbar release];
    w.toolbarStyle = NSWindowToolbarStyleUnifiedCompact;
    watchMouseDowns();

    // Known before the window is shown, and doesn't change with its size.
    // Window coordinates have their origin at the bottom left; the content
    // layout rect is the part of the window below the title bar.
    t.height = qRound(w.frame.size.height - NSMaxY(w.contentLayoutRect));
    NSButton* zoom = [w standardWindowButton:NSWindowZoomButton];
    if (zoom) t.leftInset = qRound(NSMaxX([zoom convertRect:zoom.bounds toView:nil]));
    return t;
}

bool MacWindow::startWindowDrag(QWidget* window) {
    NSWindow* w = nsWindow(window);
    if (!w || !lastMouseDown || lastMouseDown.window != w || !(NSEvent.pressedMouseButtons & 1)) return false;
    // Tracks the mouse until the button is released.
    [w performWindowDragWithEvent:lastMouseDown];
    return true;
}
