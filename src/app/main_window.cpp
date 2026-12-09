#include "app/main_window.h"
#include "core/app_types.h"
#include "i18n/strings.h"
#include "platform/mac_window.h"
#include "platform/system_info.h"
#include "platform/win_window.h"
#include "state/app_state.h"
#include "ui/dialogs/settings_dialog.h"
#include "ui/pages/drives_page.h"
#include "ui/pages/results_page.h"
#include "ui/pages/scan_page.h"
#include "ui/style/theme.h"
#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QFrame>
#include <QLayout>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPushButton>
#include <QResizeEvent>
#include <QScreen>
#include <QStackedWidget>
#include <QTimer>
#include <QWindow>
#include <cmath>

#ifdef Q_OS_WIN
#include "ui/controls/caption_buttons.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace {
// The client area is this much taller than it is wide: the results page's
// toolbar, legend, status bar and spacing. What is left for the chart is then
// about square, so the circle fills the width.
constexpr int ExtraHeight = 90;
} // namespace

MainWindow::MainWindow(AppState* state, QWidget* parent) : QMainWindow(parent), m_state(state) {
    setWindowTitle(QStringLiteral("Scandisko"));
    // The window keeps a fixed client shape; maximizing would break it.
    setWindowFlag(Qt::WindowMaximizeButtonHint, false);
    // macOS: no separate title bar; the window buttons sit in the toolbars.
    const MacWindow::TitleBar titleBar = MacWindow::useToolbarTitleBar(this);
    setMinimumSize(560, 560 + ExtraHeight);
    resize(760, 760 + ExtraHeight);

    m_pages = new QStackedWidget;
    m_drivesPage = new DrivesPage(state);
    m_scanPage = new ScanPage(state);
    m_resultsPage = new ResultsPage(state);
    m_pages->addWidget(m_drivesPage);
    m_pages->addWidget(m_scanPage);
    m_pages->addWidget(m_resultsPage);
    setCentralWidget(m_pages);

    if (titleBar.height > 0) {
        // Each page's toolbar takes the title bar's place: as tall as it, so
        // its buttons line up with the window buttons, and starting past them.
        // Text buttons get the compact height of title bar controls.
        const int gap = 12;
        for (QFrame* bar : {m_drivesPage->toolbar(), m_scanPage->toolbar(), m_resultsPage->toolbar()}) {
            bar->setFixedHeight(titleBar.height);
            bar->layout()->setContentsMargins(titleBar.leftInset + gap, 0, gap, 0);
            const QList<QPushButton*> buttons = bar->findChildren<QPushButton*>(Qt::FindDirectChildrenOnly);
            for (QPushButton* b : buttons) {
                b->setProperty("compact", true);   // see the style sheet in theme.cpp
                b->setFixedHeight(titleBar.height - 14);
            }
            bar->installEventFilter(this);
        }
    }

#ifdef Q_OS_WIN
    // Windows: no title bar either. Each toolbar runs to the top edge and ends
    // with the window buttons; the native frame stays around the rest.
    for (QFrame* bar : {m_drivesPage->toolbar(), m_scanPage->toolbar(), m_resultsPage->toolbar()}) {
        auto* l = static_cast<QBoxLayout*>(bar->layout());
        QMargins m = l->contentsMargins();
        m.setRight(0);
        l->setContentsMargins(m);
        l->addSpacing(4);
        l->addWidget(new CaptionButtons);
        bar->installEventFilter(this);
    }
#endif

#ifdef Q_OS_MACOS
    buildSettingsMenu();
#endif

    connect(m_drivesPage, &DrivesPage::settingsRequested, this, &MainWindow::openSettings);
    connect(m_resultsPage, &ResultsPage::settingsRequested, this, &MainWindow::openSettings);
    connect(m_drivesPage, &DrivesPage::accessFixRequested, this, &MainWindow::fixAccess);
    connect(m_resultsPage, &ResultsPage::accessFixRequested, this, &MainWindow::fixAccess);
    // Coming back from System Settings: Full Disk Access may have been turned on.
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState s) {
        if (s != Qt::ApplicationActive) return;
        m_drivesPage->updateAccessNote();
        m_resultsPage->updateAccess();
    });

    connect(m_state, &AppState::scanStateChanged, this, &MainWindow::showPageForState);
    connect(m_state, &AppState::stateChanged, this, &MainWindow::onStateChanged);
    connect(m_state, &AppState::languageChanged, this, &MainWindow::onLanguageChanged);
    connect(m_state, &AppState::deleteError, this, [this](const QString& message) {
        QMessageBox::warning(this, Strings::instance().t("delete.error_title"), message);
    });

    SystemInfo::useDarkTitleBar(reinterpret_cast<void*>(winId()), Theme::Bar);
    WinWindow::removeTitleBar(this);
    showPageForState();
}

void MainWindow::showPageForState() {
    switch (m_state->scanState()) {
    case ScanState::Idle:
    case ScanState::Error:
        // "New Scan" from the results page starts with no drives picked.
        if (m_pages->currentWidget() == m_resultsPage) m_drivesPage->clearSelection();
        m_drivesPage->refresh();
        m_pages->setCurrentWidget(m_drivesPage);
        break;
    case ScanState::Scanning:
    case ScanState::Building:
        m_scanPage->updateFromState();
        m_pages->setCurrentWidget(m_scanPage);
        break;
    case ScanState::Completed:
        m_resultsPage->setDiscoTime(m_scanPage->animationSeconds());
        m_resultsPage->updateFromState();
        m_pages->setCurrentWidget(m_resultsPage);
        break;
    }
}

void MainWindow::onStateChanged() {
    if (m_pages->currentWidget() == m_scanPage)
        m_scanPage->updateFromState();
    else if (m_pages->currentWidget() == m_resultsPage)
        m_resultsPage->updateFromState();
}

void MainWindow::onLanguageChanged() {
#ifdef Q_OS_MACOS
    updateMenuTexts();
#endif
    m_drivesPage->refresh();
    m_scanPage->updateFromState();
    m_resultsPage->updateFromState();
}

#ifdef Q_OS_MACOS
// Settings have their own menu, right after the app menu (Settings > Open
// Settings…, ⌘,), rather than a button in the window. NoRole keeps Qt from
// moving the item into the app menu, as it would by its text.
void MainWindow::buildSettingsMenu() {
    m_settingsMenu = menuBar()->addMenu(QString());
    m_settingsAction = m_settingsMenu->addAction(QString());
    m_settingsAction->setMenuRole(QAction::NoRole);
    m_settingsAction->setShortcut(QKeySequence::Preferences);
    connect(m_settingsAction, &QAction::triggered, this, &MainWindow::openSettings);
    updateMenuTexts();
}

void MainWindow::updateMenuTexts() {
    auto& s = Strings::instance();
    m_settingsMenu->setTitle(s.t("toolbar.settings"));
    m_settingsAction->setText(s.t("menu.open_settings"));
}
#endif

void MainWindow::fixAccess() {
    switch (SystemInfo::accessFix()) {
    case SystemInfo::AccessFix::None: break;
    case SystemInfo::AccessFix::RestartAsAdmin: restartAsAdmin(); break;
    case SystemInfo::AccessFix::GrantFullDiskAccess: SystemInfo::openFullDiskAccessSettings(); break;
    }
}

void MainWindow::restartAsAdmin() {
    QStringList args;
    if (!m_state->targetPath().isEmpty() && m_state->scanState() == ScanState::Completed)
        args << QStringLiteral("--scan") << m_state->targetPaths();
    if (SystemInfo::restartElevated(args)) qApp->quit();
}

int MainWindow::minimumClientWidth() const {
    const QSize m = minimumSize().expandedTo(minimumSizeHint());
    return qMax(m.width(), m.height() - ExtraHeight);
}

bool MainWindow::nativeEvent(const QByteArray& eventType, void* message, qintptr* result) {
#ifdef Q_OS_WIN
    auto* msg = static_cast<MSG*>(message);
    if (msg->message == WM_SIZING) {
        // Constrain the interactive drag rect so the client area keeps its
        // shape (height = width + ExtraHeight). Physical pixels here.
        auto* r = reinterpret_cast<RECT*>(msg->lParam);
        RECT wr, cr;
        GetWindowRect(msg->hwnd, &wr);
        GetClientRect(msg->hwnd, &cr);
        const int frameW = (wr.right - wr.left) - (cr.right - cr.left);
        const int frameH = (wr.bottom - wr.top) - (cr.bottom - cr.top);
        const int clientW = (r->right - r->left) - frameW;
        const int clientH = (r->bottom - r->top) - frameH;
        const qreal dpr = devicePixelRatioF();
        const int extra = qRound(ExtraHeight * dpr);

        const WPARAM edge = msg->wParam;
        int w = 0;
        if (edge == WMSZ_LEFT || edge == WMSZ_RIGHT)
            w = clientW;
        else if (edge == WMSZ_TOP || edge == WMSZ_BOTTOM)
            w = clientH - extra;
        else
            w = qMax(clientW, clientH - extra);

        // Never taller than the monitor's work area. Windows clamps the
        // height to its max track size on its own; the client shape would
        // then break and resizeEvent() would fight the drag (twitching).
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        if (GetMonitorInfoW(MonitorFromRect(r, MONITOR_DEFAULTTONEAREST), &mi))
            w = qMin(w, (mi.rcWork.bottom - mi.rcWork.top) - frameH - extra);

        w = qMax(w, static_cast<int>(std::ceil(minimumClientWidth() * dpr)));
        const int h = w + extra;

        if (edge == WMSZ_LEFT || edge == WMSZ_TOPLEFT || edge == WMSZ_BOTTOMLEFT)
            r->left = r->right - w - frameW;
        else
            r->right = r->left + w + frameW;

        if (edge == WMSZ_TOP || edge == WMSZ_TOPLEFT || edge == WMSZ_TOPRIGHT)
            r->top = r->bottom - h - frameH;
        else
            r->bottom = r->top + h + frameH;

        *result = TRUE;
        return true;
    }
    if (WinWindow::handleNativeEvent(message, result)) return true;
#endif
    return QMainWindow::nativeEvent(eventType, message, result);
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event) {
    // A press on a toolbar that no control inside it took (empty space, the
    // logo, a label) moves the window, as the title bar it replaces would.
    if (event->type() == QEvent::MouseButtonPress
        && static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton) {
#ifdef Q_OS_WIN
        // Through Windows' own move loop: Snap and Aero Shake work as usual.
        if (windowHandle() && windowHandle()->startSystemMove()) return true;
#else
        if (MacWindow::startWindowDrag(this)) return true;
#endif
    }
#ifdef Q_OS_WIN
    // A right-click there opens the window menu, unless it was on a button.
    if (event->type() == QEvent::MouseButtonRelease
        && static_cast<QMouseEvent*>(event)->button() == Qt::RightButton) {
        auto* bar = static_cast<QWidget*>(watched);
        QWidget* w = bar->childAt(static_cast<QMouseEvent*>(event)->position().toPoint());
        while (w && w != bar && !qobject_cast<QAbstractButton*>(w)) w = w->parentWidget();
        if (!qobject_cast<QAbstractButton*>(w)) {
            WinWindow::showSystemMenu(this);
            return true;
        }
    }
#endif
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::resizeEvent(QResizeEvent* event) {
    QMainWindow::resizeEvent(event);
    // Catch-all for resizes not going through WM_SIZING (other platforms,
    // programmatic resizes, Aero Snap): snap back to the window's shape.
    if (isMaximized() || isFullScreen()) return;
    const QSize s = event->size();
    // 1px slack: WM_SIZING works in physical pixels and may round either way.
    if (std::abs(s.height() - s.width() - ExtraHeight) <= 1) return;
    // Follow whichever dimension the user changed more; on a tie, shrink to fit.
    const int fromH = s.height() - ExtraHeight;
    const QSize old = event->oldSize();
    int w = 0;
    if (!old.isValid())
        w = qMin(s.width(), fromH);
    else {
        const int dw = std::abs(s.width() - old.width());
        const int dh = std::abs(s.height() - old.height());
        w = dw > dh ? s.width() : dh > dw ? fromH : qMin(s.width(), fromH);
    }
    // Same cap as in WM_SIZING: a size the screen can't hold would be
    // clamped by the system and this would retry it forever.
    if (const QScreen* sc = screen()) {
        const int frameH = frameGeometry().height() - height();
        w = qMin(w, sc->availableGeometry().height() - frameH - ExtraHeight);
    }
    w = qMax(w, minimumClientWidth());
    const QSize target(w, w + ExtraHeight);
    QTimer::singleShot(0, this, [this, target] {
        if (!isMaximized() && !isFullScreen() && size() != target) resize(target);
    });
}

void MainWindow::openSettings() {
    SettingsDialog dialog(m_state, this);
    dialog.exec();
}
