#include "ui/pages/results_page.h"
#include "core/app_types.h"
#include "core/file_types.h"
#include "core/scan_tree.h"
#include "i18n/strings.h"
#include "platform/system_info.h"
#include "state/app_state.h"
#include "ui/chart/legend_widget.h"
#include "ui/chart/sunburst_layout.h"
#include "ui/chart/sunburst_widget.h"
#include "ui/controls/bar_frame.h"
#include "ui/controls/breadcrumb_bar.h"
#include "ui/controls/icon_button.h"
#include "ui/controls/item_menu.h"
#include "ui/controls/logo_mark.h"
#include "ui/controls/status_line.h"
#include "ui/layout_metrics.h"
#include "ui/style/icons.h"
#include "ui/style/palette.h"
#include "ui/style/theme.h"
#include <QButtonGroup>
#include <QDir>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>
#include <algorithm>

namespace {

QString duration(qint64 ms) {
    const qint64 sec = ms / 1000;
    if (sec < 60) return QStringLiteral("%1s").arg(std::max<qint64>(sec, ms > 0 ? 1 : 0));
    if (sec < 3600) return QStringLiteral("%1m %2s").arg(sec / 60).arg(sec % 60);
    return QStringLiteral("%1h %2m").arg(sec / 3600).arg((sec / 60) % 60);
}

} // namespace

ResultsPage::ResultsPage(AppState* state, QWidget* parent) : QWidget(parent), m_state(state) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    root->addWidget(m_toolbar = buildToolbar());

    // Chart + key
    auto* body = new QVBoxLayout;
    body->setContentsMargins(ChartFrame::Left, ChartFrame::Top, ChartFrame::Right, ChartFrame::Bottom);
    body->setSpacing(ChartFrame::LegendGap);
    m_chart = new SunburstWidget;
    body->addWidget(m_chart, 1);
    m_legend = new LegendWidget;
    body->addWidget(m_legend);
    root->addLayout(body, 1);

    root->addWidget(buildStatusBar());
    m_menu = new ItemMenu(this);
    connectSignals();
    updateTexts();
}

void ResultsPage::setDiscoTime(double seconds) {
    m_chart->setDiscoTime(seconds);
}

QFrame* ResultsPage::buildToolbar() {
    QFrame* toolbar = makeBarFrame(false);
    toolbar->setFixedHeight(44);
    auto* tl = new QHBoxLayout(toolbar);
    tl->setContentsMargins(12, 0, 8, 0);
    tl->setSpacing(4);
#ifndef Q_OS_MACOS   // macOS shows the app's name in the menu bar
    tl->addWidget(new LogoMark(false));
    tl->addSpacing(6);
#endif
    m_backBtn = new IconButton(Icon::Back, 30, 16);
    m_homeBtn = new IconButton(Icon::Home, 30, 15);
    tl->addWidget(m_backBtn);
    tl->addWidget(m_homeBtn);
    tl->addSpacing(6);
    tl->addWidget(makeBarSeparator(16));
    tl->addSpacing(6);
    m_crumbs = new BreadcrumbBar;
    tl->addWidget(m_crumbs, 1);

    tl->addSpacing(4);
    tl->addWidget(buildSizeSwitch());
    tl->addSpacing(4);
    m_rescanBtn = new IconButton(Icon::Rescan, 30, 15);
    m_settingsBtn = new IconButton(Icon::Settings, 30, 15);
    tl->addWidget(m_rescanBtn);
    tl->addWidget(m_settingsBtn);
#ifdef Q_OS_MACOS
    m_settingsBtn->hide();   // in the app menu: Scandisko > Settings…
#endif
    m_newScanBtn = new QPushButton;
    m_newScanBtn->setProperty("kind", QStringLiteral("primary"));
    m_newScanBtn->setIcon(Icons::make(Icon::Plus, Theme::OnAccent, 13, 2.4));
    m_newScanBtn->setIconSize(QSize(13, 13));
    m_newScanBtn->setFixedHeight(30);
    m_newScanBtn->setFont(Theme::font(12, QFont::Bold));
    m_newScanBtn->setCursor(Qt::PointingHandCursor);
    tl->addSpacing(4);
    tl->addWidget(m_newScanBtn);
    return toolbar;
}

QFrame* ResultsPage::buildSizeSwitch() {
    auto* seg = new QFrame;
    seg->setObjectName(QStringLiteral("seg"));
    seg->setStyleSheet(
        QStringLiteral("QFrame#seg { background: %1; border: 1px solid %2; border-radius: 7px; }"
                       "QPushButton { border: 0; background: transparent; color: %3; padding: 0 10px;"
                       "  min-height: 24px; max-height: 24px; border-radius: 5px; font-weight: 500; }"
                       "QPushButton:hover { color: %4; background: transparent; }"
                       "QPushButton:checked { background: %5; color: %4; }")
            .arg(Theme::css(Theme::SegmentFill), Theme::css(Theme::SegmentBorder),
                 Theme::css(Theme::TextMuted), Theme::css(Theme::TextStrong), Theme::css(Theme::SegmentOn)));
    seg->setFixedHeight(30);
    auto* sl = new QHBoxLayout(seg);
    sl->setContentsMargins(2, 2, 2, 2);
    sl->setSpacing(2);
    m_sizeBtn = new QPushButton;
    m_diskBtn = new QPushButton;
    auto* group = new QButtonGroup(this);
    for (QPushButton* b : {m_sizeBtn, m_diskBtn}) {
        b->setCheckable(true);
        b->setFont(Theme::font(12, QFont::Medium));
        b->setCursor(Qt::PointingHandCursor);
        group->addButton(b);
        sl->addWidget(b);
    }
    return seg;
}

QFrame* ResultsPage::buildStatusBar() {
    QFrame* status = makeBarFrame(true);
    status->setFixedHeight(ChartFrame::StatusBar);
    auto* stl = new QHBoxLayout(status);
    stl->setContentsMargins(14, 0, 14, 0);
    stl->setSpacing(10);
    m_status = new StatusLine;
    stl->addWidget(m_status, 1);
    m_skipped = new QWidget;
    auto* skl = new QHBoxLayout(m_skipped);
    skl->setContentsMargins(0, 0, 0, 0);
    skl->setSpacing(6);
    auto* warnIcon = new QLabel;
    warnIcon->setPixmap(Icons::make(Icon::ShieldAlert, Theme::Warn, 13, 2.0).pixmap(13, 13));
    m_skippedText = new QLabel;
    m_skippedText->setFont(Theme::font(12));
    m_skippedText->setStyleSheet(Theme::textStyle(Theme::Warn));
    skl->addWidget(warnIcon);
    skl->addWidget(m_skippedText);
    stl->addWidget(m_skipped);
    m_accessBtn = new QPushButton;
    m_accessBtn->setProperty("kind", QStringLiteral("warn"));
    m_accessBtn->setFont(Theme::font(11, QFont::DemiBold));
    m_accessBtn->setStyleSheet(QStringLiteral(
        "QPushButton { min-height: 20px; max-height: 20px; padding: 0 9px; border-radius: 6px; }"));
    m_accessBtn->setCursor(Qt::PointingHandCursor);
    stl->addWidget(m_accessBtn);
    return status;
}

void ResultsPage::connectSignals() {
    connect(m_backBtn, &QAbstractButton::clicked, m_state, &AppState::navigateBack);
    connect(m_homeBtn, &QAbstractButton::clicked, m_state, &AppState::navigateToRoot);
    connect(m_crumbs, &BreadcrumbBar::crumbClicked, this, [this](NodeIndex n) {
        if (!m_state->tree()) return;
        if (n == m_state->tree()->root())
            m_state->navigateToRoot();
        else
            m_state->navigateInto(n);
    });
    connect(m_sizeBtn, &QAbstractButton::clicked, this, [this] { m_state->setSizeMode(SizeMode::Logical); });
    connect(m_diskBtn, &QAbstractButton::clicked, this, [this] { m_state->setSizeMode(SizeMode::OnDisk); });
    connect(m_rescanBtn, &QAbstractButton::clicked, this, [this] {
        if (!m_state->targetPaths().isEmpty()) m_state->startScan(m_state->targetPaths());
    });
    connect(m_settingsBtn, &QAbstractButton::clicked, this, &ResultsPage::settingsRequested);
    connect(m_newScanBtn, &QPushButton::clicked, m_state, &AppState::resetToIdle);
    connect(m_accessBtn, &QPushButton::clicked, this, &ResultsPage::accessFixRequested);

    connect(m_chart, &SunburstWidget::navigateInto, m_state, &AppState::navigateInto);
    connect(m_chart, &SunburstWidget::navigateUp, m_state, &AppState::navigateUp);
    connect(m_chart, &SunburstWidget::toggleSmallGroup, m_state, &AppState::toggleSmallGroup);
    connect(m_chart, &SunburstWidget::hoverChanged, this, &ResultsPage::updateStatus);
    connect(m_chart, &SunburstWidget::legendChanged, this,
            [this] { m_legend->setKeys(m_chart->legendKeys()); });
    connect(m_chart, &SunburstWidget::contextMenuRequested, this, &ResultsPage::showItemMenu);

    connect(m_menu, &ItemMenu::closed, this, [this] { m_chart->setMenuSegment(-1); });
    connect(m_menu, &ItemMenu::showInExplorer, this, [this] { m_state->openInExplorer(m_menuNode); });
    connect(m_menu, &ItemMenu::copyPath, this, [this] { m_state->copyPath(m_menuNode); });
    // Both run after the popup has closed.
    connect(m_menu, &ItemMenu::trashRequested, this, [this] {
        const NodeIndex n = m_menuNode;
        QMetaObject::invokeMethod(
            this, [this, n] { m_state->moveToTrash(n, static_cast<quintptr>(window()->winId())); },
            Qt::QueuedConnection);
    });
    connect(m_menu, &ItemMenu::deletePermanentlyRequested, this, [this] {
        const NodeIndex n = m_menuNode;
        QMetaObject::invokeMethod(this, [this, n] { confirmAndDelete(n); }, Qt::QueuedConnection);
    });
}

void ResultsPage::updateTexts() {
    auto& s = Strings::instance();
    m_backBtn->setToolTip(s.t("results.back"));
    m_homeBtn->setToolTip(s.t("results.root"));
    m_rescanBtn->setToolTip(s.t("results.rescan"));
    m_settingsBtn->setToolTip(s.t("toolbar.settings"));
    m_sizeBtn->setText(s.t("results.size"));
    m_diskBtn->setText(s.t("results.on_disk"));
    m_sizeBtn->setToolTip(s.t("results.size_tip"));
    m_diskBtn->setToolTip(s.t("results.on_disk_tip"));
    m_newScanBtn->setText(s.t("results.new_scan"));
}

void ResultsPage::updateAccess() {
    auto& s = Strings::instance();
    m_accessFix = SystemInfo::accessFix();
    switch (m_accessFix) {
    case SystemInfo::AccessFix::None: break;
    case SystemInfo::AccessFix::RestartAsAdmin: m_accessBtn->setText(s.t("admin.restart")); break;
    case SystemInfo::AccessFix::GrantFullDiskAccess: m_accessBtn->setText(s.t("fda.open")); break;
    }
    m_accessBtn->setVisible(m_state->skippedFolders() > 0 && m_accessFix != SystemInfo::AccessFix::None);
}

void ResultsPage::updateFromState() {
    updateTexts();
    ScanTree* tree = m_state->tree();
    if (!tree) return;

    const NodeIndex cur = m_state->chartRoot();
    const bool atRoot = cur == tree->root();
    m_backBtn->setEnabled(m_state->canNavigateBack());
    m_homeBtn->setEnabled(!atRoot);

    updateCrumbs();

    const bool logical = m_state->sizeMode() == SizeMode::Logical;
    m_sizeBtn->setChecked(logical);
    m_diskBtn->setChecked(!logical);

    m_chart->setRootLabel(m_state->targetLabel());
    m_chart->setShowLabels(m_state->chartLabels());
    m_chart->setData(tree, cur, m_state->expandedSmallGroups(), m_state->sizeMode());
    m_legend->setKeys(m_chart->legendKeys());

    const int skipped = m_state->skippedFolders();
    m_skippedText->setText(
        Strings::instance().t("status.skipped", {{"count", Strings::instance().locale().toString(skipped)}}));
    m_skipped->setVisible(skipped > 0);
    updateAccess();

    updateStatus();
}

void ResultsPage::updateCrumbs() {
    const ScanTree* tree = m_state->tree();
    QStringList names;
    QVector<NodeIndex> nodes;
    for (NodeIndex n = m_state->chartRoot(); n != NoNode; n = tree->parent(n)) {
        QString name = tree->name(n);
        if (n == tree->root())
            name = tree->hasVirtualRoot() ? m_state->targetLabel()
                                          : QDir::toNativeSeparators(m_state->targetPath());
        names.prepend(name);
        nodes.prepend(n);
    }
    m_crumbs->setCrumbs(names, nodes);
}

void ResultsPage::updateStatus() {
    auto& s = Strings::instance();
    const ArcSegment* seg = m_chart->hoveredSegment();
    if (!seg || seg->depth == 0) {
        m_status->set(Theme::Ok, s.t("status.files", {{"count", s.locale().toString(m_state->fileCount())}}),
                      s.t("status.summary", {{"time", duration(m_state->scanDurationMs())}}));
        return;
    }

    const QString size = formatSize(seg->logicalSize);
    const QString onDisk = formatSize(seg->size);
    const QString sizes = size == onDisk ? size : s.t("status.sizes", {{"size", size}, {"on_disk", onDisk}});
    if (seg->kind == ScanNodeKind::Inaccessible) {
        QString info = QStringLiteral("· ") + onDisk;
        if (m_accessFix == SystemInfo::AccessFix::RestartAsAdmin)
            info += QStringLiteral(" · ") + s.t("status.run_as_admin");
        else if (m_accessFix == SystemInfo::AccessFix::GrantFullDiskAccess)
            info += QStringLiteral(" · ") + s.t("status.allow_fda");
        m_status->set(Theme::Warn, s.t("legend.inaccessible"), info);
    } else if (seg->kind == ScanNodeKind::FreeSpace) {
        m_status->set(keyColor(ColorKey::Free), s.t("legend.free"), QStringLiteral("· ") + onDisk);
    } else if (seg->isSmallGroup) {
        m_status->set(seg->color, seg->name,
                      QStringLiteral("· ") + sizes + QStringLiteral(" · ") + s.t("status.click_show"));
    } else {
        // Name and size are in the chart's center; the status bar says where it is.
        const QString path = seg->nodeIndex != NoNode
            ? QDir::toNativeSeparators(m_state->tree()->path(seg->nodeIndex))
            : seg->name;
        m_status->set(seg->color, path, QString());
    }
}

void ResultsPage::showItemMenu(int segmentIndex, const QPoint& globalPos) {
    const ArcSegment* seg = m_chart->segment(segmentIndex);
    if (!seg || seg->nodeIndex == NoNode) {
        m_chart->setMenuSegment(-1);
        return;
    }
    m_menuNode = seg->nodeIndex;
    // A whole drive (or the scanned folder) can be shown or copied, not deleted.
    m_menu->setDeleteVisible(m_state->tree() && !m_state->tree()->isScanRoot(m_menuNode));
    const QString sizeLine = Strings::instance().t(
        "menu.sizes", {{"size", formatSize(seg->logicalSize)}, {"on_disk", formatSize(seg->size)}});
    m_menu->popup(seg->name, sizeLine, globalPos);
}

void ResultsPage::confirmAndDelete(NodeIndex idx) {
    ScanTree* tree = m_state->tree();
    if (!tree || idx == NoNode || idx >= tree->nodeCount() || tree->isScanRoot(idx)) return;

    auto& s = Strings::instance();
    const bool isDir = tree->kind(idx) == ScanNodeKind::Directory;
    const QString text = s.t(isDir ? "delete.confirm_folder" : "delete.confirm_file",
                             {{"name", tree->name(idx)}, {"size", formatSize(tree->size(idx))}});

    QMessageBox box(QMessageBox::Warning, s.t("delete.confirm_title"), text, QMessageBox::NoButton, this);
    box.setInformativeText(QDir::toNativeSeparators(tree->path(idx)) + u"\n\n" + s.t("delete.cannot_undo"));
    QPushButton* deleteBtn =
        box.addButton(s.t("actions.delete_permanently_confirm"), QMessageBox::DestructiveRole);
    deleteBtn->setProperty("kind", QStringLiteral("danger"));
    QPushButton* cancelBtn = box.addButton(s.t("actions.cancel"), QMessageBox::RejectRole);
    box.setDefaultButton(cancelBtn);
    box.setEscapeButton(cancelBtn);
    box.exec();

    if (box.clickedButton() == deleteBtn)
        m_state->deletePermanently(idx, static_cast<quintptr>(window()->winId()));
}
