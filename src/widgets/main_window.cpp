#include "main_window.h"
#include "drives_page.h"
#include "scan_page.h"
#include "results_page.h"
#include "settings_dialog.h"
#include "state/app_state.h"
#include "i18n/strings.h"
#include "platform/system_info.h"
#include <QApplication>
#include <QMessageBox>
#include <QResizeEvent>
#include <QStackedWidget>
#include <QTimer>
#include <cmath>

#ifdef Q_OS_WIN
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
}

MainWindow::MainWindow(AppState* state, QWidget* parent)
    : QMainWindow(parent), m_state(state)
{
    setWindowTitle("Scandisko");
    // The window keeps a fixed client shape; maximizing would break it.
    setWindowFlag(Qt::WindowMaximizeButtonHint, false);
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

    SystemInfo::useDarkTitleBar(reinterpret_cast<void*>(winId()));
    showPageForState();
}

void MainWindow::showPageForState() {
    switch (m_state->scanState()) {
    case ScanState::Idle:
    case ScanState::Error:
        // "New Scan" from the results page starts with no drives picked.
        if (m_pages->currentWidget() == m_resultsPage)
            m_drivesPage->clearSelection();
        m_drivesPage->refresh();
        m_pages->setCurrentWidget(m_drivesPage);
        break;
    case ScanState::Scanning:
    case ScanState::Building:
        m_scanPage->updateFromState();
        m_pages->setCurrentWidget(m_scanPage);
        break;
    case ScanState::Completed:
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
    m_drivesPage->refresh();
    m_scanPage->updateFromState();
    m_resultsPage->updateFromState();
}

void MainWindow::fixAccess() {
    switch (SystemInfo::accessFix()) {
    case SystemInfo::AccessFix::None:                break;
    case SystemInfo::AccessFix::RestartAsAdmin:      restartAsAdmin(); break;
    case SystemInfo::AccessFix::GrantFullDiskAccess: SystemInfo::openFullDiskAccessSettings(); break;
    }
}

void MainWindow::restartAsAdmin() {
    QStringList args;
    if (!m_state->targetPath().isEmpty() && m_state->scanState() == ScanState::Completed)
        args << QStringLiteral("--scan") << m_state->targetPaths();
    if (SystemInfo::restartElevated(args))
        qApp->quit();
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
        int w;
        if (edge == WMSZ_LEFT || edge == WMSZ_RIGHT)
            w = clientW;
        else if (edge == WMSZ_TOP || edge == WMSZ_BOTTOM)
            w = clientH - extra;
        else
            w = qMax(clientW, clientH - extra);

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
#endif
    return QMainWindow::nativeEvent(eventType, message, result);
}

void MainWindow::resizeEvent(QResizeEvent* event) {
    QMainWindow::resizeEvent(event);
    // Catch-all for resizes not going through WM_SIZING (other platforms,
    // programmatic resizes, Aero Snap): snap back to the window's shape.
    if (isMaximized() || isFullScreen())
        return;
    const QSize s = event->size();
    // 1px slack: WM_SIZING works in physical pixels and may round either way.
    if (std::abs(s.height() - s.width() - ExtraHeight) <= 1)
        return;
    // Follow whichever dimension the user changed more; on a tie, shrink to fit.
    const int fromH = s.height() - ExtraHeight;
    const QSize old = event->oldSize();
    int w;
    if (!old.isValid())
        w = qMin(s.width(), fromH);
    else {
        const int dw = std::abs(s.width() - old.width());
        const int dh = std::abs(s.height() - old.height());
        w = dw > dh ? s.width() : dh > dw ? fromH : qMin(s.width(), fromH);
    }
    w = qMax(w, minimumClientWidth());
    const QSize target(w, w + ExtraHeight);
    QTimer::singleShot(0, this, [this, target]() {
        if (!isMaximized() && !isFullScreen() && size() != target)
            resize(target);
    });
}

void MainWindow::openSettings() {
    SettingsDialog dialog(m_state, this);
    dialog.exec();
}
