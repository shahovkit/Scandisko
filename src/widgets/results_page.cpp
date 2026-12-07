#include "results_page.h"
#include "icons.h"
#include "item_menu.h"
#include "theme.h"
#include "charts/sunburst_widget.h"
#include "i18n/strings.h"
#include "platform/system_info.h"
#include "state/app_state.h"
#include <QButtonGroup>
#include <QDir>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>
#include <cmath>

namespace {

QBrush swatchStripes(ColorKey key) {
    const bool free = key == ColorKey::Free;
    const QColor a = free ? QColor(0x13, 0x18, 0x22) : QColor(0xF5, 0xB8, 0x68);
    const QColor b = free ? QColor(0x2A, 0x33, 0x44) : QColor(0xB9, 0x80, 0x2F);
    QImage img(16, 16, QImage::Format_ARGB32_Premultiplied);
    img.fill(a);
    QPainter p(&img);
    p.fillRect(QRect(0, 0, 8, 16), b);
    p.end();
    QBrush brush(img);
    QTransform t;
    t.rotate(45);
    t.scale(0.25, 0.25);
    brush.setTransform(t);
    return brush;
}

QString duration(qint64 ms) {
    const qint64 sec = ms / 1000;
    if (sec < 60) return QStringLiteral("%1s").arg(std::max<qint64>(sec, ms > 0 ? 1 : 0));
    if (sec < 3600) return QStringLiteral("%1m %2s").arg(sec / 60).arg(sec % 60);
    return QStringLiteral("%1h %2m").arg(sec / 3600).arg((sec / 60) % 60);
}

QFrame* makeBar(bool top) {
    auto* bar = new QFrame;
    bar->setObjectName(QStringLiteral("bar"));
    bar->setStyleSheet(QStringLiteral("QFrame#bar { background: #090C11; border: 0; border-%1: 1px solid #1A202B; }")
                           .arg(top ? QStringLiteral("top") : QStringLiteral("bottom")));
    return bar;
}

} // namespace

// --- BreadcrumbBar ---

void ResultsPage::setDiscoTime(double seconds) {
    m_chart->setDiscoTime(seconds);
}

BreadcrumbBar::BreadcrumbBar(QWidget* parent) : QWidget(parent) {
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setFixedHeight(28);
}

void BreadcrumbBar::setCrumbs(const QStringList& names, const QVector<NodeIndex>& nodes) {
    m_names = names;
    m_nodes = nodes;
    m_hover = -1;
    update();
}

QVector<BreadcrumbBar::Item> BreadcrumbBar::layoutItems() const {
    const QFont normal = Theme::font(13, QFont::Medium);
    const QFont last = Theme::font(13, QFont::DemiBold);
    const double chevron = 12, padX = 6;
    const int n = m_names.size();

    auto textW = [&](int i) {
        return QFontMetricsF(i == n - 1 ? last : normal).horizontalAdvance(m_names[i]);
    };

    // Drop leading crumbs (after an ellipsis) until the rest fits.
    int first = 0;
    const double ellipsisW = QFontMetricsF(normal).horizontalAdvance(QStringLiteral("…")) + 2 * padX;
    auto total = [&](int from) {
        double w = from > 0 ? ellipsisW + chevron : 0;
        for (int i = from; i < n; ++i) w += textW(i) + 2 * padX + (i > from ? chevron : 0);
        return w;
    };
    while (first < n - 1 && total(first) > width()) ++first;

    QVector<Item> items;
    double x = 0;
    if (first > 0) {
        items.append({QStringLiteral("…"), m_nodes[first - 1], QRectF(x, 2, ellipsisW, 24), false, false});
        x += ellipsisW;
    }
    for (int i = first; i < n; ++i) {
        const bool chev = i > first || first > 0;
        if (chev) x += chevron;
        double w = textW(i) + 2 * padX;
        QString text = m_names[i];
        if (x + w > width()) {
            w = std::max(0.0, width() - x);
            text = QFontMetricsF(i == n - 1 ? last : normal).elidedText(text, Qt::ElideMiddle, std::max(0.0, w - 2 * padX));
        }
        items.append({text, m_nodes[i], QRectF(x, 2, w, 24), i == n - 1, chev});
        x += w;
    }
    return items;
}

void BreadcrumbBar::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const auto items = layoutItems();
    for (int i = 0; i < items.size(); ++i) {
        const Item& it = items[i];
        if (it.chevronBefore)
            Icons::paint(p, Icon::ChevronRight, QRectF(it.rect.left() - 12, 8, 12, 12),
                         QColor(0x4A, 0x54, 0x68), 2.2);
        const bool hover = i == m_hover && !it.isLast;
        if (hover) {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0x1A, 0x21, 0x30));
            p.drawRoundedRect(it.rect, 6, 6);
        }
        p.setFont(Theme::font(13, it.isLast ? QFont::DemiBold : QFont::Medium));
        p.setPen(it.isLast ? QColor(0xF1, 0xF4, 0xF9) : hover ? Theme::TextStrong : Theme::TextMuted);
        p.drawText(it.rect, Qt::AlignCenter, it.text);
    }
}

void BreadcrumbBar::mouseMoveEvent(QMouseEvent* e) {
    const auto items = layoutItems();
    int h = -1;
    for (int i = 0; i < items.size(); ++i)
        if (items[i].rect.contains(e->position()) && !items[i].isLast) h = i;
    if (h != m_hover) {
        m_hover = h;
        setCursor(h >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
        update();
    }
}

void BreadcrumbBar::mousePressEvent(QMouseEvent* e) {
    if (e->button() != Qt::LeftButton) return;
    const auto items = layoutItems();
    for (const auto& it : items) {
        if (it.rect.contains(e->position()) && !it.isLast) {
            emit crumbClicked(it.node);
            return;
        }
    }
    e->ignore();   // not on a link: to the toolbar, which drags the window
}

void BreadcrumbBar::leaveEvent(QEvent*) {
    m_hover = -1;
    update();
}

// --- LegendWidget ---

LegendWidget::LegendWidget(QWidget* parent) : QWidget(parent) {
    QSizePolicy sp(QSizePolicy::Preferred, QSizePolicy::Preferred);
    sp.setHeightForWidth(true);
    setSizePolicy(sp);
}

void LegendWidget::setKeys(const QVector<ColorKey>& keys) {
    if (m_keys == keys) return;
    m_keys = keys;
    updateGeometry();
    update();
}

double LegendWidget::itemWidth(ColorKey key) {
    return 7 + 9 + 6 + QFontMetricsF(Theme::font(12)).horizontalAdvance(keyLabel(key)) + 7;
}

QVector<QVector<int>> LegendWidget::rows(const QVector<ColorKey>& keys, int width) {
    const double maxW = std::min(width, 720);
    QVector<QVector<int>> out;
    double x = 0;
    for (int i = 0; i < keys.size(); ++i) {
        const double w = itemWidth(keys[i]);
        if (out.isEmpty() || (x + w > maxW && !out.last().isEmpty())) {
            out.append(QVector<int>());
            x = 0;
        }
        out.last().append(i);
        x += w + 2;
    }
    return out;
}

int LegendWidget::reservedHeight(int width) {
    QVector<ColorKey> every;
    for (int k = 0; k < static_cast<int>(ColorKey::Count); ++k) every.append(static_cast<ColorKey>(k));
    return static_cast<int>(rows(every, width).size()) * 22;
}

QSize LegendWidget::sizeHint() const {
    return {400, heightForWidth(width() > 0 ? width() : 700)};
}

void LegendWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QFont f = Theme::font(12);
    p.setFont(f);
    const auto lines = rows(m_keys, width());
    // Centered in the room kept for every kind.
    double y = std::floor((height() - lines.size() * 22) / 2.0);
    for (const auto& row : lines) {
        double rowW = -2;
        for (int i : row) rowW += itemWidth(m_keys[i]) + 2;
        double x = (width() - rowW) / 2.0;
        for (int i : row) {
            const ColorKey key = m_keys[i];
            const QRectF sw(x + 7, y + 11 - 4.5, 9, 9);
            p.setPen(Qt::NoPen);
            if (key == ColorKey::Free || key == ColorKey::Inaccessible)
                p.setBrush(swatchStripes(key));
            else
                p.setBrush(keyColor(key));
            p.drawRoundedRect(sw, 3, 3);
            p.setPen(QColor(0xAE, 0xB7, 0xC6));
            p.drawText(QRectF(sw.right() + 6, y, itemWidth(key), 22), Qt::AlignLeft | Qt::AlignVCenter,
                       keyLabel(key));
            x += itemWidth(key) + 2;
        }
        y += 22;
    }
}

// --- StatusLine ---

StatusLine::StatusLine(QWidget* parent) : QWidget(parent) {
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
}

void StatusLine::set(const QColor& chip, const QString& name, const QString& info, bool pattern) {
    m_chip = chip;
    m_name = name;
    m_info = info;
    m_pattern = pattern;
    update();
}

void StatusLine::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF chip(0, (height() - 8) / 2.0, 8, 8);
    p.setPen(Qt::NoPen);
    p.setBrush(m_chip);
    p.drawRoundedRect(chip, 2, 2);

    double x = 18;
    const double maxX = width();
    QFont nameFont = Theme::font(12, QFont::Medium);
    QFont infoFont = Theme::font(12);
    const QFontMetricsF nm(nameFont), im(infoFont);
    // With nothing after it (a full path) the name may take the whole line.
    const double nameRoom = m_info.isEmpty() ? maxX - x : std::min(maxX - x, maxX * 0.6);
    const QString name = nm.elidedText(m_name, Qt::ElideMiddle, std::max(0.0, nameRoom));
    p.setFont(nameFont);
    p.setPen(Theme::Text);
    p.drawText(QRectF(x, 0, maxX - x, height()), Qt::AlignLeft | Qt::AlignVCenter, name);
    x += nm.horizontalAdvance(name) + 6;
    if (x < maxX && !m_info.isEmpty()) {
        p.setFont(infoFont);
        p.setPen(Theme::TextMuted);
        p.drawText(QRectF(x, 0, maxX - x, height()), Qt::AlignLeft | Qt::AlignVCenter,
                   im.elidedText(m_info, Qt::ElideRight, maxX - x));
    }
}

// --- ResultsPage ---

ResultsPage::ResultsPage(AppState* state, QWidget* parent)
    : QWidget(parent), m_state(state)
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // Toolbar
    auto* toolbar = m_toolbar = makeBar(false);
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
    auto* sep = new QWidget;
    sep->setFixedSize(1, 16);
    sep->setStyleSheet(QStringLiteral("background: #2A3242;"));
    tl->addSpacing(6);
    tl->addWidget(sep);
    tl->addSpacing(6);
    m_crumbs = new BreadcrumbBar;
    tl->addWidget(m_crumbs, 1);

    auto* seg = new QFrame;
    seg->setObjectName(QStringLiteral("seg"));
    seg->setStyleSheet(QStringLiteral(
        "QFrame#seg { background: #10141D; border: 1px solid #222937; border-radius: 7px; }"
        "QPushButton { border: 0; background: transparent; color: #9AA4B5; padding: 0 10px;"
        "  min-height: 24px; max-height: 24px; border-radius: 5px; font-weight: 500; }"
        "QPushButton:hover { color: #FFFFFF; background: transparent; }"
        "QPushButton:checked { background: #232B3B; color: #FFFFFF; }"));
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
    tl->addSpacing(4);
    tl->addWidget(seg);
    tl->addSpacing(4);
    m_rescanBtn = new IconButton(Icon::Rescan, 30, 15);
    m_settingsBtn = new IconButton(Icon::Settings, 30, 15);
    tl->addWidget(m_rescanBtn);
    tl->addWidget(m_settingsBtn);
#ifdef Q_OS_MACOS
    m_settingsBtn->hide();   // in the app menu: Scandisko > Settings…
#endif
    m_newScanBtn = new QPushButton;
    m_newScanBtn->setProperty("kind", "primary");
    m_newScanBtn->setIcon(Icons::make(Icon::Plus, Theme::OnAccent, 13, 2.4));
    m_newScanBtn->setIconSize(QSize(13, 13));
    m_newScanBtn->setFixedHeight(30);
    m_newScanBtn->setFont(Theme::font(12, QFont::Bold));
    m_newScanBtn->setCursor(Qt::PointingHandCursor);
    tl->addSpacing(4);
    tl->addWidget(m_newScanBtn);
    root->addWidget(toolbar);

    // Chart + key
    auto* body = new QVBoxLayout;
    body->setContentsMargins(ChartFrame::Left, ChartFrame::Top, ChartFrame::Right, ChartFrame::Bottom);
    body->setSpacing(ChartFrame::LegendGap);
    m_chart = new SunburstWidget;
    body->addWidget(m_chart, 1);
    m_legend = new LegendWidget;
    body->addWidget(m_legend);
    root->addLayout(body, 1);

    // Status bar
    auto* status = makeBar(true);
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
    m_skippedText->setStyleSheet(QStringLiteral("color: #F5B868;"));
    skl->addWidget(warnIcon);
    skl->addWidget(m_skippedText);
    stl->addWidget(m_skipped);
    m_accessBtn = new QPushButton;
    m_accessBtn->setProperty("kind", "warn");
    m_accessBtn->setFont(Theme::font(11, QFont::DemiBold));
    m_accessBtn->setStyleSheet(QStringLiteral(
        "QPushButton { min-height: 20px; max-height: 20px; padding: 0 9px; border-radius: 6px; }"));
    m_accessBtn->setCursor(Qt::PointingHandCursor);
    stl->addWidget(m_accessBtn);
    root->addWidget(status);

    m_menu = new ItemMenu(this);

    // Wiring
    connect(m_backBtn, &QAbstractButton::clicked, m_state, &AppState::navigateBack);
    connect(m_homeBtn, &QAbstractButton::clicked, m_state, &AppState::navigateToRoot);
    connect(m_crumbs, &BreadcrumbBar::crumbClicked, this, [this](NodeIndex n) {
        if (!m_state->tree()) return;
        if (n == m_state->tree()->root()) m_state->navigateToRoot();
        else m_state->navigateInto(n);
    });
    connect(m_sizeBtn, &QAbstractButton::clicked, this, [this]() { m_state->setSizeMode(SizeMode::Logical); });
    connect(m_diskBtn, &QAbstractButton::clicked, this, [this]() { m_state->setSizeMode(SizeMode::OnDisk); });
    connect(m_rescanBtn, &QAbstractButton::clicked, this, [this]() {
        if (!m_state->targetPaths().isEmpty()) m_state->startScan(m_state->targetPaths());
    });
    connect(m_settingsBtn, &QAbstractButton::clicked, this, &ResultsPage::settingsRequested);
    connect(m_newScanBtn, &QPushButton::clicked, m_state, &AppState::resetToIdle);
    connect(m_accessBtn, &QPushButton::clicked, this, &ResultsPage::accessFixRequested);

    connect(m_chart, &SunburstWidget::navigateInto, m_state, &AppState::navigateInto);
    connect(m_chart, &SunburstWidget::navigateUp, m_state, &AppState::navigateUp);
    connect(m_chart, &SunburstWidget::selectNode, m_state, &AppState::selectNode);
    connect(m_chart, &SunburstWidget::toggleSmallGroup, m_state, &AppState::toggleSmallGroup);
    connect(m_chart, &SunburstWidget::hoverChanged, this, &ResultsPage::updateStatus);
    connect(m_chart, &SunburstWidget::legendChanged, this, [this]() { m_legend->setKeys(m_chart->legendKeys()); });
    connect(m_chart, &SunburstWidget::contextMenuRequested, this, &ResultsPage::showItemMenu);

    connect(m_menu, &ItemMenu::closed, this, [this]() { m_chart->setMenuSegment(-1); });
    connect(m_menu, &ItemMenu::showInExplorer, this, [this]() { m_state->openInExplorer(m_menuNode); });
    connect(m_menu, &ItemMenu::copyPath, this, [this]() { m_state->copyPath(m_menuNode); });
    // Both run after the popup has closed.
    connect(m_menu, &ItemMenu::trashRequested, this, [this]() {
        const NodeIndex n = m_menuNode;
        QMetaObject::invokeMethod(this, [this, n]() {
            m_state->moveToTrash(n, static_cast<quintptr>(window()->winId()));
        }, Qt::QueuedConnection);
    });
    connect(m_menu, &ItemMenu::deletePermanentlyRequested, this, [this]() {
        const NodeIndex n = m_menuNode;
        QMetaObject::invokeMethod(this, [this, n]() { confirmAndDelete(n); }, Qt::QueuedConnection);
    });

    updateTexts();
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
    case SystemInfo::AccessFix::None:                break;
    case SystemInfo::AccessFix::RestartAsAdmin:      m_accessBtn->setText(s.t("admin.restart")); break;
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

    QStringList names;
    QVector<NodeIndex> nodes;
    for (NodeIndex n = cur; n != NoNode; n = tree->parent(n)) {
        QString name = tree->name(n);
        if (n == tree->root())
            name = tree->hasVirtualRoot() ? m_state->targetLabel()
                                          : QDir::toNativeSeparators(m_state->targetPath());
        names.prepend(name);
        nodes.prepend(n);
    }
    m_crumbs->setCrumbs(names, nodes);

    const bool logical = m_state->sizeMode() == SizeMode::Logical;
    m_sizeBtn->setChecked(logical);
    m_diskBtn->setChecked(!logical);

    m_chart->setRootLabel(m_state->targetLabel());
    m_chart->setShowLabels(m_state->chartLabels());
    m_chart->setData(tree, cur, m_state->expandedSmallGroups(), m_state->sizeMode());
    m_legend->setKeys(m_chart->legendKeys());

    const int skipped = m_state->skippedFolders();
    const QLocale loc = Strings::instance().language() == QLatin1String("ru") ? QLocale(QLocale::Russian)
                                                                             : QLocale(QLocale::English);
    m_skippedText->setText(Strings::instance().t("status.skipped", {{"count", loc.toString(skipped)}}));
    m_skipped->setVisible(skipped > 0);
    updateAccess();

    updateStatus();
}

void ResultsPage::updateStatus() {
    auto& s = Strings::instance();
    const ArcSegment* seg = m_chart->hoveredSegment();
    if (!seg || seg->depth == 0) {
        const QLocale loc = s.language() == QLatin1String("ru") ? QLocale(QLocale::Russian)
                                                               : QLocale(QLocale::English);
        m_status->set(Theme::Ok, s.t("status.files", {{"count", loc.toString(m_state->fileCount())}}),
                      s.t("status.summary", {{"time", duration(m_state->scanDurationMs())}}));
        return;
    }

    const QString size = formatSize(seg->logicalSize);
    const QString onDisk = formatSize(seg->size);
    const QString sizes = size == onDisk ? size
                                         : s.t("status.sizes", {{"size", size}, {"on_disk", onDisk}});
    if (seg->kind == ScanNodeKind::Inaccessible) {
        QString info = QStringLiteral("· ") + onDisk;
        if (m_accessFix == SystemInfo::AccessFix::RestartAsAdmin)
            info += QStringLiteral(" · ") + s.t("status.run_as_admin");
        else if (m_accessFix == SystemInfo::AccessFix::GrantFullDiskAccess)
            info += QStringLiteral(" · ") + s.t("status.allow_fda");
        m_status->set(Theme::Warn, s.t("legend.inaccessible"), info);
    } else if (seg->kind == ScanNodeKind::FreeSpace) {
        m_status->set(QColor(0x2A, 0x33, 0x44), s.t("legend.free"), QStringLiteral("· ") + onDisk);
    } else if (seg->isSmallGroup) {
        m_status->set(seg->color, seg->name, QStringLiteral("· ") + sizes + QStringLiteral(" · ") + s.t("status.click_show"));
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
    box.setInformativeText(QDir::toNativeSeparators(tree->path(idx)) + "\n\n" + s.t("delete.cannot_undo"));
    QPushButton* deleteBtn = box.addButton(s.t("actions.delete_permanently_confirm"), QMessageBox::DestructiveRole);
    deleteBtn->setProperty("kind", "danger");
    QPushButton* cancelBtn = box.addButton(s.t("actions.cancel"), QMessageBox::RejectRole);
    box.setDefaultButton(cancelBtn);
    box.setEscapeButton(cancelBtn);
    box.exec();

    if (box.clickedButton() == deleteBtn)
        m_state->deletePermanently(idx, static_cast<quintptr>(window()->winId()));
}
