#include "main_window.h"
#include "toolbar_widget.h"
#include "progress_strip.h"
#include "chart_area.h"
#include "settings_dialog.h"
#include "state/app_state.h"
#include "i18n/strings.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QApplication>
#include <QPalette>
#include <QResizeEvent>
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

MainWindow::MainWindow(AppState* state, QWidget* parent)
    : QMainWindow(parent), m_state(state)
{
    setWindowTitle("Scandisko");
    // The window keeps a 1:1 client area; maximizing would break the ratio.
    setWindowFlag(Qt::WindowMaximizeButtonHint, false);
    resize(900, 900);

    auto* centralWidget = new QWidget;
    auto* mainLayout = new QVBoxLayout(centralWidget);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    m_toolbar = new ToolbarWidget(state);
    mainLayout->addWidget(m_toolbar);

    m_progressStrip = new ProgressStrip(state);
    mainLayout->addWidget(m_progressStrip);

    auto* contentLayout = new QHBoxLayout;
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(0);

    m_chartArea = new ChartArea(state);
    contentLayout->addWidget(m_chartArea, 1);

    mainLayout->addLayout(contentLayout, 1);

    setCentralWidget(centralWidget);

    connect(m_toolbar, &ToolbarWidget::settingsRequested, this, &MainWindow::openSettings);
    connect(m_state, &AppState::deleteError, this, [this](const QString& message) {
        QMessageBox::warning(this, Strings::instance().t("delete.error_title"), message);
    });

    applyTheme();
}

int MainWindow::minimumSquareSide() const {
    const QSize m = minimumSize().expandedTo(minimumSizeHint());
    return qMax(m.width(), m.height());
}

bool MainWindow::nativeEvent(const QByteArray& eventType, void* message, qintptr* result) {
#ifdef Q_OS_WIN
    auto* msg = static_cast<MSG*>(message);
    if (msg->message == WM_SIZING) {
        // Constrain the interactive drag rect so the client area stays square.
        auto* r = reinterpret_cast<RECT*>(msg->lParam);
        RECT wr, cr;
        GetWindowRect(msg->hwnd, &wr);
        GetClientRect(msg->hwnd, &cr);
        const int frameW = (wr.right - wr.left) - (cr.right - cr.left);
        const int frameH = (wr.bottom - wr.top) - (cr.bottom - cr.top);
        const int clientW = (r->right - r->left) - frameW;
        const int clientH = (r->bottom - r->top) - frameH;

        const WPARAM edge = msg->wParam;
        int side;
        if (edge == WMSZ_LEFT || edge == WMSZ_RIGHT)
            side = clientW;
        else if (edge == WMSZ_TOP || edge == WMSZ_BOTTOM)
            side = clientH;
        else
            side = qMax(clientW, clientH);

        const int minSide = static_cast<int>(std::ceil(minimumSquareSide() * devicePixelRatioF()));
        side = qMax(side, minSide);

        if (edge == WMSZ_LEFT || edge == WMSZ_TOPLEFT || edge == WMSZ_BOTTOMLEFT)
            r->left = r->right - side - frameW;
        else
            r->right = r->left + side + frameW;

        if (edge == WMSZ_TOP || edge == WMSZ_TOPLEFT || edge == WMSZ_TOPRIGHT)
            r->top = r->bottom - side - frameH;
        else
            r->bottom = r->top + side + frameH;

        *result = TRUE;
        return true;
    }
#endif
    return QMainWindow::nativeEvent(eventType, message, result);
}

void MainWindow::resizeEvent(QResizeEvent* event) {
    QMainWindow::resizeEvent(event);
    // Catch-all for resizes not going through WM_SIZING (other platforms,
    // programmatic resizes, Aero Snap): snap back to a square.
    if (isMaximized() || isFullScreen())
        return;
    const QSize s = event->size();
    if (s.width() == s.height())
        return;
    // Follow whichever dimension the user changed more; on a tie, shrink to fit.
    const QSize old = event->oldSize();
    int side;
    if (!old.isValid())
        side = qMin(s.width(), s.height());
    else {
        const int dw = std::abs(s.width() - old.width());
        const int dh = std::abs(s.height() - old.height());
        side = dw > dh ? s.width() : dh > dw ? s.height() : qMin(s.width(), s.height());
    }
    side = qMax(side, minimumSquareSide());
    QTimer::singleShot(0, this, [this, side]() {
        if (!isMaximized() && !isFullScreen() && size() != QSize(side, side))
            resize(side, side);
    });
}

void MainWindow::openSettings() {
    SettingsDialog dialog(m_state, this);
    dialog.exec();
}

void MainWindow::applyTheme() {
    qApp->setStyleSheet(QStringLiteral(
        "QWidget { background-color: #1A1A2E; color: #E0E0E0; font-size: 13px; }"
        "QPushButton { background-color: #16213E; border: 1px solid #2A2A3E; "
        "  padding: 6px 12px; border-radius: 3px; color: #E0E0E0; }"
        "QPushButton:hover { background-color: #1E2D50; }"
        "QPushButton:disabled { color: #666; }"
        "QPushButton[primary=\"true\"] { background-color: #5B8FF9; color: white; }"
        "QPushButton[primary=\"true\"]:hover { background-color: #4A7DE8; }"
        "QPushButton[danger=\"true\"] { background-color: #E53935; color: white; }"
        "QPushButton[danger=\"true\"]:hover { background-color: #C62828; }"
        "QPushButton[active=\"true\"] { background-color: #2D3F6B; border-color: #5B8FF9; }"
        "QProgressBar { background-color: #16213E; border: none; height: 4px; }"
        "QProgressBar::chunk { background-color: #5B8FF9; }"
        "QLabel { background-color: transparent; }"
        "QScrollArea { background-color: transparent; border: none; }"
        "QRadioButton { background-color: transparent; }"
        "QCheckBox { background-color: transparent; }"
        "QRadioButton { spacing: 8px; }"
        "QRadioButton::indicator { width: 14px; height: 14px; border-radius: 8px; "
        "  border: 1px solid #5A5A7A; background-color: #16213E; }"
        "QRadioButton::indicator:hover { border-color: #5B8FF9; }"
        "QRadioButton::indicator:checked { border-color: #5B8FF9; background-color: "
        "  qradialgradient(cx:0.5, cy:0.5, radius:0.5, fx:0.5, fy:0.5, "
        "  stop:0 #5B8FF9, stop:0.5 #5B8FF9, stop:0.6 #16213E, stop:1 #16213E); }"
        "QRadioButton::indicator:disabled { border-color: #3A3A4E; }"
        "QCheckBox::indicator { width: 14px; height: 14px; }"
        "QMenu { background-color: #16213E; border: 1px solid #2A2A3E; padding: 4px 0; }"
        "QMenu::item { padding: 5px 20px; }"
        "QMenu::item:selected { background-color: #2D3F6B; }"
        "QMenu::separator { height: 1px; background: #2A2A3E; margin: 4px 8px; }"
    ));

    // Force repaint of all children
    for (auto* w : findChildren<QWidget*>())
        w->update();
}
