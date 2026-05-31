#include "chart_area.h"
#include "charts/sunburst_widget.h"
#include "drives_widget.h"
#include "state/app_state.h"
#include "scanner/tree_utils.h"
#include "i18n/strings.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QLabel>

ChartArea::ChartArea(AppState* state, QWidget* parent)
    : QWidget(parent), m_state(state)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    // Navigation bar (hidden until scan completes)
    m_navBar = new QWidget;
    auto* navLayout = new QHBoxLayout(m_navBar);
    navLayout->setContentsMargins(8, 4, 8, 4);
    navLayout->setSpacing(8);

    m_backBtn = new QPushButton;
    navLayout->addWidget(m_backBtn);

    m_resetBtn = new QPushButton;
    navLayout->addWidget(m_resetBtn);

    m_pathLabel = new QLabel;
    m_pathLabel->setStyleSheet("font-size: 12px; color: rgba(224,224,224,0.6);");
    navLayout->addWidget(m_pathLabel, 1);

    m_navBar->hide();
    layout->addWidget(m_navBar);

    // Status label for non-completed states
    m_statusLabel = new QLabel;
    m_statusLabel->setAlignment(Qt::AlignCenter);
    m_statusLabel->setStyleSheet("font-size: 14px; color: rgba(224,224,224,0.5);");
    layout->addWidget(m_statusLabel);

    // Drives landing view (shown when idle so the user can click to scan)
    m_drivesWidget = new DrivesWidget;
    layout->addWidget(m_drivesWidget, 1);
    connect(m_drivesWidget, &DrivesWidget::driveSelected, m_state, &AppState::startScan);

    // Sunburst chart
    m_sunburstWidget = new SunburstWidget;
    layout->addWidget(m_sunburstWidget, 1);

    connect(m_backBtn, &QPushButton::clicked, m_state, &AppState::navigateUp);
    connect(m_resetBtn, &QPushButton::clicked, m_state, &AppState::navigateToRoot);

    connect(m_sunburstWidget, &SunburstWidget::navigateInto, m_state, &AppState::navigateInto);
    connect(m_sunburstWidget, &SunburstWidget::navigateUp, m_state, &AppState::navigateUp);
    connect(m_sunburstWidget, &SunburstWidget::selectNode, m_state, &AppState::selectNode);
    connect(m_sunburstWidget, &SunburstWidget::toggleSmallGroup, m_state, &AppState::toggleSmallGroup);
    connect(m_sunburstWidget, &SunburstWidget::hoverChanged, this, [this](const QString& path, const QString& size) {
        if (path.isEmpty()) {
            updateChart();
        } else {
            m_pathLabel->setText(path + "  (" + size + ")");
        }
    });
    connect(m_sunburstWidget, &SunburstWidget::showInExplorer, m_state, &AppState::openInExplorer);
    connect(m_sunburstWidget, &SunburstWidget::copyPath, m_state, &AppState::copyPath);
    connect(m_sunburstWidget, &SunburstWidget::deleteRequested, this, [this](const QString& path) {
        m_state->selectNode(path);
        m_state->deletePath(path);
    });

    connect(m_state, &AppState::stateChanged, this, &ChartArea::onStateChanged);
    connect(m_state, &AppState::languageChanged, this, &ChartArea::onLanguageChanged);

    updateTexts();
    updateChart();
}

void ChartArea::onStateChanged() {
    updateChart();
}

void ChartArea::onLanguageChanged() {
    updateTexts();
    if (m_drivesWidget->isVisible())
        m_drivesWidget->refresh();
}

void ChartArea::updateTexts() {
    auto& s = Strings::instance();
    m_backBtn->setText("< " + s.t("chart.back"));
    m_resetBtn->setText(s.t("chart.reset"));
}

void ChartArea::updateChart() {
    auto& s = Strings::instance();
    ScanState ss = m_state->scanState();

    if (ss != ScanState::Completed || !m_state->tree()) {
        m_sunburstWidget->hide();
        m_navBar->hide();

        if (ss == ScanState::Scanning) {
            m_drivesWidget->hide();
            m_statusLabel->setText(s.t("progress.scanning_items") + "...");
            m_statusLabel->show();
        } else if (ss == ScanState::Building) {
            m_drivesWidget->hide();
            m_statusLabel->setText(s.t("progress.building_chart"));
            m_statusLabel->show();
        } else {
            // Idle or Error: offer clickable drives to start a scan
            m_statusLabel->hide();
            m_drivesWidget->refresh();
            m_drivesWidget->show();
        }
        return;
    }

    m_drivesWidget->hide();
    m_statusLabel->hide();
    m_navBar->show();
    m_sunburstWidget->show();

    // Find chart root node
    ScanNode* chartRoot = m_state->tree();
    if (!m_state->chartRootPath().isEmpty()) {
        auto* found = findNode(m_state->indexes(), m_state->chartRootPath());
        if (found) chartRoot = found;
    }

    bool isAtRoot = (m_state->chartRootPath() == m_state->tree()->path);
    m_backBtn->setEnabled(!isAtRoot);
    m_resetBtn->setEnabled(!isAtRoot);
    m_pathLabel->setText(chartRoot->path);

    m_sunburstWidget->setData(chartRoot, m_state->colorMode(), m_state->expandedSmallGroups());
}
