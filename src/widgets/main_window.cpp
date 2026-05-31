#include "main_window.h"
#include "toolbar_widget.h"
#include "progress_strip.h"
#include "chart_area.h"
#include "details_panel.h"
#include "settings_dialog.h"
#include "state/app_state.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QApplication>
#include <QPalette>
#include <QPainter>
#include <QPixmap>

static QIcon makePanelIcon(bool showPanel) {
    QPixmap pm(32, 32);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    QColor col(200, 200, 200);
    p.setPen(QPen(col, 1.2));
    p.setBrush(Qt::NoBrush);
    // Draw panel frame
    QRectF box(6, 7, 20, 18);
    p.drawRect(box);
    // Vertical divider for right panel
    double divX = box.left() + box.width() * 0.6;
    p.drawLine(QPointF(divX, box.top()), QPointF(divX, box.bottom()));
    if (showPanel) {
        // Fill right section to indicate panel visible
        p.setBrush(QColor(200, 200, 200, 60));
        p.setPen(Qt::NoPen);
        p.drawRect(QRectF(divX, box.top(), box.right() - divX, box.height()));
    }
    return QIcon(pm);
}

MainWindow::MainWindow(AppState* state, QWidget* parent)
    : QMainWindow(parent), m_state(state)
{
    setWindowTitle("Scandisko");
    resize(1200, 800);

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

    // Toggle button for details panel — placed in toolbar area
    m_togglePanelBtn = new QPushButton;
    m_togglePanelBtn->setFixedSize(32, 28);
    m_togglePanelBtn->setCursor(Qt::PointingHandCursor);
    m_togglePanelBtn->setToolTip("Toggle details panel");
    m_togglePanelBtn->hide();
    // Insert into toolbar's layout (before settings button)
    auto* tbLayout = qobject_cast<QHBoxLayout*>(m_toolbar->layout());
    if (tbLayout) tbLayout->insertWidget(tbLayout->count() - 2, m_togglePanelBtn);


    m_detailsPanel = new DetailsPanel(state);
    contentLayout->addWidget(m_detailsPanel);

    m_togglePanelBtn->setIcon(makePanelIcon(true));
    connect(m_togglePanelBtn, &QPushButton::clicked, this, [this]() {
        m_panelUserHidden = !m_panelUserHidden;
        if (m_panelUserHidden) {
            m_detailsPanel->animateHide();
            m_togglePanelBtn->setIcon(makePanelIcon(false));
        } else {
            if (!m_state->selectedPath().isEmpty())
                m_detailsPanel->animateShow();
            m_togglePanelBtn->setIcon(makePanelIcon(true));
        }
    });

    mainLayout->addLayout(contentLayout, 1);

    setCentralWidget(centralWidget);

    m_settingsDialog = new SettingsDialog(state, this);
    m_settingsDialog->hide();

    connect(m_state, &AppState::stateChanged, this, &MainWindow::onStateChanged);
    connect(m_state, &AppState::themeChanged, this, &MainWindow::onThemeChanged);

    applyTheme();
}

void MainWindow::onStateChanged() {
    // Toggle settings dialog visibility
    if (m_state->settingsOpen() && !m_settingsDialog->isVisible()) {
        m_settingsDialog->show();
        m_settingsDialog->raise();
    } else if (!m_state->settingsOpen() && m_settingsDialog->isVisible()) {
        m_settingsDialog->hide();
    }

    // Show toggle button when scan completed
    bool completed = m_state->scanState() == ScanState::Completed;
    m_togglePanelBtn->setVisible(completed);

    // If user manually hid the panel, keep it hidden
    if (m_panelUserHidden && !m_state->selectedPath().isEmpty()) {
        m_detailsPanel->animateHide();
    }
}

void MainWindow::onThemeChanged() {
    applyTheme();
}

void MainWindow::applyTheme() {
    bool dark = m_state->themeMode() == AppThemeMode::Dark;

    if (dark) {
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
            "QRadioButton::indicator { width: 14px; height: 14px; }"
            "QCheckBox::indicator { width: 14px; height: 14px; }"
            "QMenu { background-color: #16213E; border: 1px solid #2A2A3E; padding: 4px 0; }"
            "QMenu::item { padding: 5px 20px; }"
            "QMenu::item:selected { background-color: #2D3F6B; }"
            "QMenu::separator { height: 1px; background: #2A2A3E; margin: 4px 8px; }"
        ));
    } else {
        qApp->setStyleSheet(QStringLiteral(
            "QWidget { background-color: #F5F5F5; color: #333333; font-size: 13px; }"
            "QPushButton { background-color: #FFFFFF; border: 1px solid #DDDDDD; "
            "  padding: 6px 12px; border-radius: 3px; color: #333333; }"
            "QPushButton:hover { background-color: #EEEEEE; }"
            "QPushButton:disabled { color: #AAA; }"
            "QPushButton[primary=\"true\"] { background-color: #3366CC; color: white; }"
            "QPushButton[primary=\"true\"]:hover { background-color: #2855BB; }"
            "QPushButton[danger=\"true\"] { background-color: #E53935; color: white; }"
            "QPushButton[danger=\"true\"]:hover { background-color: #C62828; }"
            "QPushButton[active=\"true\"] { background-color: #D4E3FF; border-color: #3366CC; }"
            "QProgressBar { background-color: #E0E0E0; border: none; height: 4px; }"
            "QProgressBar::chunk { background-color: #3366CC; }"
            "QLabel { background-color: transparent; }"
            "QScrollArea { background-color: transparent; border: none; }"
            "QRadioButton { background-color: transparent; }"
            "QCheckBox { background-color: transparent; }"
            "QRadioButton::indicator { width: 14px; height: 14px; }"
            "QCheckBox::indicator { width: 14px; height: 14px; }"
            "QMenu { background-color: #FFFFFF; border: 1px solid #DDDDDD; padding: 4px 0; }"
            "QMenu::item { padding: 5px 20px; }"
            "QMenu::item:selected { background-color: #D4E3FF; }"
            "QMenu::separator { height: 1px; background: #DDDDDD; margin: 4px 8px; }"
        ));
    }

    // Force repaint of all children
    for (auto* w : findChildren<QWidget*>())
        w->update();
}
