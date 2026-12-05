#include "win_window.h"

#include <QWidget>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <windowsx.h>

// The window keeps its normal style (WS_OVERLAPPEDWINDOW), so Windows still
// draws the borders, shadow and rounded corners and offers resizing, Snap,
// Alt+Space and the taskbar menu. Only its WM_NCCALCSIZE answer changes: the
// client area starts at the window's top edge instead of below the title bar.
// Windows Terminal and Chrome remove their title bars the same way. The top
// resize edge then lies in the client area, so WM_NCHITTEST reports it.

namespace {

const wchar_t* const NoTitleBarProp = L"Scandisko.NoTitleBar";

// The invisible resize border Windows puts around the window, in physical px.
int resizeBorder(HWND hwnd) {
    const UINT dpi = GetDpiForWindow(hwnd);
    return GetSystemMetricsForDpi(SM_CYSIZEFRAME, dpi) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
}

// Parts of the title bar Windows would still find from the window's style.
bool isTitleBarHit(LRESULT hit) {
    switch (hit) {
    case HTCAPTION: case HTSYSMENU: case HTMENU: case HTHELP:
    case HTMINBUTTON: case HTMAXBUTTON: case HTCLOSE:
        return true;
    default:
        return false;
    }
}

} // namespace

void WinWindow::removeTitleBar(QWidget* window) {
    const HWND hwnd = reinterpret_cast<HWND>(window->winId());
    SetPropW(hwnd, NoTitleBarProp, reinterpret_cast<HANDLE>(1));
    // Has Windows ask for the frame again, now answered without a title bar.
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                 SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

bool WinWindow::handleNativeEvent(void* message, qintptr* result) {
    const MSG* msg = static_cast<MSG*>(message);
    if ((msg->message != WM_NCCALCSIZE && msg->message != WM_NCHITTEST)
            || !GetPropW(msg->hwnd, NoTitleBarProp))
        return false;
    const HWND hwnd = msg->hwnd;

    if (msg->message == WM_NCCALCSIZE) {
        if (!msg->wParam)
            return false;
        // Windows works out the borders; the top edge then goes back up to the
        // window's own. A maximized window reaches past the screen by its
        // resize border on every side, which must stay out of view.
        auto* params = reinterpret_cast<NCCALCSIZE_PARAMS*>(msg->lParam);
        const LONG top = params->rgrc[0].top;
        DefWindowProcW(hwnd, msg->message, msg->wParam, msg->lParam);
        params->rgrc[0].top = top;
        if (IsZoomed(hwnd))
            params->rgrc[0].top += resizeBorder(hwnd);
        *result = 0;
        return true;
    }

    // WM_NCHITTEST. The sides and bottom are still frame; Windows answers for
    // them. What was the title bar is now client area: the app's toolbar takes
    // its clicks and moves the window itself (it knows which parts are
    // controls). Only a strip along the top edge resizes, as the frame did.
    *result = DefWindowProcW(hwnd, msg->message, msg->wParam, msg->lParam);
    if (isTitleBarHit(*result))
        *result = HTCLIENT;
    if (*result == HTCLIENT && !IsZoomed(hwnd)) {
        POINT pt{GET_X_LPARAM(msg->lParam), GET_Y_LPARAM(msg->lParam)};
        ScreenToClient(hwnd, &pt);
        RECT client;
        GetClientRect(hwnd, &client);
        const int border = resizeBorder(hwnd);
        if (pt.y >= 0 && pt.y < border)
            *result = pt.x < border ? HTTOPLEFT : pt.x >= client.right - border ? HTTOPRIGHT : HTTOP;
    }
    return true;
}

void WinWindow::showSystemMenu(QWidget* window) {
    const HWND hwnd = reinterpret_cast<HWND>(window->winId());
    const HMENU menu = GetSystemMenu(hwnd, FALSE);
    if (!menu)
        return;
    // Windows only updates these items for menus it opens itself.
    const bool zoomed = IsZoomed(hwnd);
    const LONG style = GetWindowLongW(hwnd, GWL_STYLE);
    const auto enable = [menu](UINT item, bool on) {
        EnableMenuItem(menu, item, MF_BYCOMMAND | (on ? MF_ENABLED : MF_GRAYED));
    };
    enable(SC_RESTORE, zoomed);
    enable(SC_MOVE, !zoomed);
    enable(SC_SIZE, !zoomed && (style & WS_THICKFRAME));
    enable(SC_MINIMIZE, style & WS_MINIMIZEBOX);
    enable(SC_MAXIMIZE, !zoomed && (style & WS_MAXIMIZEBOX));

    POINT pt;
    GetCursorPos(&pt);   // physical pixels, unlike Qt's global positions
    const UINT align = GetSystemMetrics(SM_MENUDROPALIGNMENT) ? TPM_RIGHTALIGN : TPM_LEFTALIGN;
    const UINT command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | align,
                                        pt.x, pt.y, 0, hwnd, nullptr);
    if (command)
        PostMessageW(hwnd, WM_SYSCOMMAND, command, 0);
}
