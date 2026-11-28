#include "details_panel.h"
#include "state/app_state.h"
#include "charts/chart_colors.h"
#include "i18n/strings.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QMessageBox>

DetailsPanel::DetailsPanel(AppState* state, QWidget* parent)
    : QWidget(parent), m_state(state)
{
    setMaximumWidth(0);
    setMinimumWidth(0);

    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);

    m_scrollArea = new QScrollArea;
    m_scrollArea->setWidgetResizable(true);
    m_scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    m_content = new QWidget;
    m_contentLayout = new QVBoxLayout(m_content);
    m_contentLayout->setContentsMargins(12, 12, 12, 12);
    m_contentLayout->setSpacing(6);
    m_contentLayout->setAlignment(Qt::AlignTop);

    m_scrollArea->setWidget(m_content);
    mainLayout->addWidget(m_scrollArea);

    m_animation = new QPropertyAnimation(this, "panelWidth", this);
    m_animation->setDuration(200);
    m_animation->setEasingCurve(QEasingCurve::OutCubic);

    connect(m_state, &AppState::stateChanged, this, &DetailsPanel::onStateChanged);
    connect(m_state, &AppState::languageChanged, this, [this]() { updateDisplay(); });

    updateDisplay();
}

void DetailsPanel::setPanelWidth(int w) {
    setMaximumWidth(w);
    setMinimumWidth(w);
}

void DetailsPanel::animateShow() {
    if (m_visible) return;
    m_visible = true;
    m_animation->stop();
    m_animation->setStartValue(maximumWidth());
    m_animation->setEndValue(PanelWidth);
    m_animation->start();
}

void DetailsPanel::animateHide() {
    if (!m_visible) return;
    m_visible = false;
    m_animation->stop();
    m_animation->setStartValue(maximumWidth());
    m_animation->setEndValue(0);
    m_animation->start();
}

void DetailsPanel::onStateChanged() {
    updateDisplay();
}

static QLabel* makeDetailRow(const QString& label, const QString& value) {
    auto* l = new QLabel(QString("<span style='color:rgba(224,224,224,0.6);font-size:12px;'>%1</span>"
                                 "&nbsp;&nbsp;<span style='font-size:12px;'>%2</span>")
                         .arg(label.toHtmlEscaped(), value.toHtmlEscaped()));
    l->setWordWrap(true);
    return l;
}

void DetailsPanel::updateDisplay() {
    // Clear existing content
    QLayoutItem* item;
    while ((item = m_contentLayout->takeAt(0)) != nullptr) {
        delete item->widget();
        delete item;
    }

    auto& s = Strings::instance();
    ScanTree* tree = m_state->tree();
    NodeIndex selIdx = m_state->selectedNode();

    // Only show when a node is selected
    if (selIdx == NoNode || !tree) {
        animateHide();
        return;
    }

    animateShow();

    QString nodeName = tree->name(selIdx);
    ScanNodeKind nodeKind = tree->kind(selIdx);
    qint64 nodeSize = tree->size(selIdx);
    QString nodePath = tree->path(selIdx);

    // Name
    auto* nameLabel = new QLabel(displayName(nodeName, nodeKind));
    nameLabel->setStyleSheet("font-size: 16px; font-weight: bold;");
    nameLabel->setWordWrap(true);
    m_contentLayout->addWidget(nameLabel);

    m_contentLayout->addSpacing(6);

    // Path
    m_contentLayout->addWidget(makeDetailRow(s.t("details.path"), nodePath));

    // Size
    m_contentLayout->addWidget(makeDetailRow(s.t("details.size"), formatSize(nodeSize)));

    // % of parent
    NodeIndex parentIdx = tree->parent(selIdx);
    if (parentIdx != NoNode) {
        qint64 parentSize = tree->size(parentIdx);
        if (parentSize > 0) {
            double pct = static_cast<double>(nodeSize) / parentSize * 100.0;
            m_contentLayout->addWidget(makeDetailRow(s.t("details.percent_of_parent"),
                                                     QString::number(pct, 'f', 1) + "%"));
        }
    }

    // Type
    QString kindLabel;
    switch (nodeKind) {
    case ScanNodeKind::Directory:    kindLabel = s.t("details.directory"); break;
    case ScanNodeKind::File:         kindLabel = s.t("details.file"); break;
    case ScanNodeKind::FreeSpace:    kindLabel = s.t("details.free_space"); break;
    case ScanNodeKind::Inaccessible: kindLabel = s.t("details.inaccessible"); break;
    }
    m_contentLayout->addWidget(makeDetailRow(s.t("details.type"), kindLabel));

    // Items count for directories
    if (nodeKind == ScanNodeKind::Directory) {
        m_contentLayout->addWidget(makeDetailRow(s.t("details.items"),
                                                 QString::number(tree->childCount(selIdx))));
    }

    // Inaccessible dirs
    QStringList inaccessDirs = tree->inaccessibleDirs(selIdx);
    if (!inaccessDirs.isEmpty()) {
        m_contentLayout->addSpacing(8);
        auto* header = new QLabel(s.t("details.inaccessible_dirs",
                                      {{"count", QString::number(inaccessDirs.size())}}));
        header->setStyleSheet("font-size: 12px; font-weight: 500;");
        m_contentLayout->addWidget(header);

        for (const auto& dir : inaccessDirs) {
            auto* dirLabel = new QLabel(dir);
            dirLabel->setStyleSheet("font-size: 11px; padding-left: 8px;");
            dirLabel->setWordWrap(true);
            m_contentLayout->addWidget(dirLabel);
        }
    }

    // Action buttons (not for free space / inaccessible)
    bool isSpecial = (nodeKind == ScanNodeKind::FreeSpace || nodeKind == ScanNodeKind::Inaccessible);
    if (!isSpecial) {
        m_contentLayout->addSpacing(12);

        // Open / Show in Explorer
        auto* openBtn = new QPushButton(nodeKind == ScanNodeKind::Directory
                                        ? s.t("actions.open") : s.t("actions.show_in_explorer"));
        connect(openBtn, &QPushButton::clicked, this, [this, selIdx]() {
            m_state->openInExplorer(selIdx);
        });
        m_contentLayout->addWidget(openBtn);

        // Copy Path
        auto* copyBtn = new QPushButton(s.t("actions.copy_path"));
        connect(copyBtn, &QPushButton::clicked, this, [this, selIdx]() {
            m_state->copyPath(selIdx);
        });
        m_contentLayout->addWidget(copyBtn);

        // Delete
        auto* deleteBtn = new QPushButton(s.t("actions.delete"));
        deleteBtn->setStyleSheet("color: #E53935;");
        connect(deleteBtn, &QPushButton::clicked, this, [this, selIdx]() {
            m_state->deletePath(selIdx);
        });
        m_contentLayout->addWidget(deleteBtn);

        // Rescan
        auto* rescanBtn = new QPushButton(s.t("actions.rescan_folder"));
        connect(rescanBtn, &QPushButton::clicked, this, [this, selIdx, nodeKind, parentIdx]() {
            if (!m_state->tree()) return;
            NodeIndex folderIdx = (nodeKind == ScanNodeKind::Directory) ? selIdx : parentIdx;
            if (folderIdx != NoNode)
                m_state->startScan(m_state->tree()->path(folderIdx));
        });
        m_contentLayout->addWidget(rescanBtn);
    }

    m_contentLayout->addStretch();
}
