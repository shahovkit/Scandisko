#include "chart_area.h"
#include "charts/sunburst_widget.h"
#include "drives_widget.h"
#include "state/app_state.h"
#include "charts/chart_colors.h"
#include "i18n/strings.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QLabel>
#include <QMessageBox>
#include <QEvent>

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
    // Don't let long paths dictate the window's minimum width; the text is
    // elided to whatever width the layout gives the label instead.
    m_pathLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_pathLabel->setMinimumWidth(0);
    m_pathLabel->installEventFilter(this);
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
    connect(m_sunburstWidget, &SunburstWidget::hoverChanged, this, [this](NodeIndex idx, const QString& size) {
        if (idx == NoNode) {
            updateChart();
        } else if (m_state->tree()) {
            setPathText(m_state->tree()->path(idx) + "  (" + size + ")");
        }
    });
    connect(m_sunburstWidget, &SunburstWidget::showInExplorer, m_state, &AppState::openInExplorer);
    connect(m_sunburstWidget, &SunburstWidget::copyPath, m_state, &AppState::copyPath);
    connect(m_sunburstWidget, &SunburstWidget::deleteRequested, this, [this](NodeIndex idx) {
        confirmAndDelete(idx);
    });

    connect(m_state, &AppState::stateChanged, this, &ChartArea::onStateChanged);
    connect(m_state, &AppState::languageChanged, this, &ChartArea::onLanguageChanged);

    updateTexts();
    updateChart();
}

void ChartArea::confirmAndDelete(NodeIndex idx) {
    ScanTree* tree = m_state->tree();
    if (!tree || idx == NoNode) return;

    auto& s = Strings::instance();
    const bool isDir = tree->kind(idx) == ScanNodeKind::Directory;
    const QString text = s.t(isDir ? "delete.confirm_folder" : "delete.confirm_file",
                             {{"name", displayName(tree->name(idx), tree->kind(idx))},
                              {"size", formatSize(tree->size(idx))}});

    QMessageBox box(QMessageBox::Warning, s.t("delete.confirm_title"), text,
                    QMessageBox::NoButton, this);
    box.setInformativeText(tree->path(idx) + "\n\n" + s.t("delete.cannot_undo"));
    QPushButton* deleteBtn = box.addButton(s.t("actions.delete"), QMessageBox::DestructiveRole);
    deleteBtn->setProperty("danger", true);
    QPushButton* cancelBtn = box.addButton(s.t("actions.cancel"), QMessageBox::RejectRole);
    box.setDefaultButton(cancelBtn);
    box.setEscapeButton(cancelBtn);
    box.exec();

    if (box.clickedButton() == deleteBtn)
        m_state->deletePath(idx);
}

bool ChartArea::eventFilter(QObject* obj, QEvent* event) {
    if (obj == m_pathLabel && event->type() == QEvent::Resize)
        updatePathElision();
    return QWidget::eventFilter(obj, event);
}

void ChartArea::setPathText(const QString& text) {
    m_fullPathText = text;
    m_pathLabel->setToolTip(text);
    updatePathElision();
}

void ChartArea::updatePathElision() {
    const int width = m_pathLabel->contentsRect().width();
    m_pathLabel->setText(m_pathLabel->fontMetrics().elidedText(
        m_fullPathText, Qt::ElideMiddle, qMax(0, width)));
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

    NodeIndex chartRoot = m_state->chartRoot();
    bool isAtRoot = (chartRoot == m_state->tree()->root());
    m_backBtn->setEnabled(!isAtRoot);
    m_resetBtn->setEnabled(!isAtRoot);
    setPathText(m_state->tree()->path(chartRoot));

    m_sunburstWidget->setData(m_state->tree(), chartRoot, m_state->expandedSmallGroups());
}
