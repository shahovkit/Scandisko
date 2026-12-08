#include "ui/pages/drives_page.h"
#include "core/app_types.h"
#include "core/file_types.h"
#include "i18n/strings.h"
#include "platform/system_info.h"
#include "state/app_state.h"
#include "ui/controls/icon_button.h"
#include "ui/controls/logo_mark.h"
#include "ui/style/icons.h"
#include "ui/style/theme.h"
#include <QDir>
#include <QFileDialog>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

namespace {

QString kindLabel(SystemInfo::VolumeKind kind) {
    auto& s = Strings::instance();
    switch (kind) {
    case SystemInfo::VolumeKind::System: return s.t("drives.kind.system");
    case SystemInfo::VolumeKind::Removable: return s.t("drives.kind.removable");
    case SystemInfo::VolumeKind::Network: return s.t("drives.kind.network");
    case SystemInfo::VolumeKind::Optical: return s.t("drives.kind.optical");
    case SystemInfo::VolumeKind::Local: break;
    }
    return s.t("drives.kind.local");
}

int usedPercent(const SystemInfo::Volume& v) {
    if (v.total <= 0) return 0;
    const qint64 used = std::max<qint64>(v.total - v.free, 0);
    return static_cast<int>(std::lround(100.0 * used / v.total));
}

QFrame* makeBar(QWidget* parent, bool top) {
    auto* bar = new QFrame(parent);
    bar->setObjectName(QStringLiteral("bar"));
    bar->setStyleSheet(
        QStringLiteral("QFrame#bar { background: #090C11; border: 0; border-%1: 1px solid #1A202B; }")
            .arg(top ? QStringLiteral("top") : QStringLiteral("bottom")));
    return bar;
}

} // namespace

// --- DriveCard ---

DriveCard::DriveCard(const SystemInfo::Volume& volume, QWidget* parent)
    : QAbstractButton(parent),
      m_volume(volume) {
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_Hover);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setToolTip(QDir::toNativeSeparators(volume.rootPath));
}

void DriveCard::setSelected(bool on) {
    if (m_selected == on) return;
    m_selected = on;
    update();
}

void DriveCard::enterEvent(QEnterEvent* e) {
    m_hover = true;
    update();
    QAbstractButton::enterEvent(e);
}
void DriveCard::leaveEvent(QEvent* e) {
    m_hover = false;
    update();
    QAbstractButton::leaveEvent(e);
}

void DriveCard::keyPressEvent(QKeyEvent* e) {
    if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) {
        emit activated();
        return;
    }
    QAbstractButton::keyPressEvent(e);
}

void DriveCard::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    auto& s = Strings::instance();

    const int pct = usedPercent(m_volume);
    const bool almostFull = pct >= 90;
    const QColor color = almostFull ? Theme::Warn : Theme::Accent;

    // Card
    const QRectF box = QRectF(rect()).adjusted(1, 1, -1, -1);
    if (m_selected) {
        QColor glow = Theme::Accent;
        for (int i = 3; i >= 1; --i) {
            glow.setAlpha(10 * (4 - i));
            p.setPen(QPen(glow, i * 2.0));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(box, 12, 12);
        }
    }
    p.setBrush(m_selected ? Theme::CardOn : m_hover ? Theme::CardHover : Theme::Card);
    p.setPen(QPen(m_selected                    ? Theme::Accent
                      : (m_hover || hasFocus()) ? Theme::CardBorderHover
                                                : Theme::CardBorder,
                  m_selected ? 1.5 : 1.0));
    p.drawRoundedRect(box, 12, 12);

    const double pad = 14;
    const double right = width() - pad;

    // Icon tile
    const QRectF tile(pad, pad + 4, 36, 36);
    p.setBrush(QColor(0x17, 0x1D, 0x29));
    p.setPen(QPen(QColor(0x22, 0x2A, 0x3A), 1));
    p.drawRoundedRect(tile.adjusted(0.5, 0.5, -0.5, -0.5), 9, 9);
    Icons::paint(p, Icon::Drive, QRectF(tile.center().x() - 8.5, tile.center().y() - 8.5, 17, 17),
                 QColor(0xC3, 0xCA, 0xD7), 1.7);

    // Pick mark on the tile's corner: an empty ring, filled with a tick when picked.
    const QRectF mark(tile.right() - 11, tile.top() - 5, 16, 16);
    if (m_selected) {
        p.setPen(QPen(Theme::CardOn, 2));
        p.setBrush(Theme::Accent);
        p.drawEllipse(mark);
        QPen tick(Theme::OnAccent, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        p.setPen(tick);
        p.setBrush(Qt::NoBrush);
        QPainterPath t;
        t.moveTo(mark.left() + 4.5, mark.center().y() + 0.2);
        t.lineTo(mark.left() + 7, mark.center().y() + 2.6);
        t.lineTo(mark.right() - 4, mark.center().y() - 2.4);
        p.drawPath(t);
    } else {
        p.setPen(QPen(m_hover ? QColor(0x5A, 0x66, 0x80) : QColor(0x3A, 0x44, 0x58), 1.5));
        p.setBrush(m_hover ? Theme::CardHover : Theme::Card);
        p.drawEllipse(mark.adjusted(1, 1, -1, -1));
    }

    // Usage ring
    const QRectF ring(right - 44, pad, 44, 44);
    const QRectF ringArc = ring.adjusted(4, 4, -4, -4);   // r = 18
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(0x1C, 0x22, 0x31), 5));
    p.drawEllipse(ringArc);
    if (pct > 0) {
        p.setPen(QPen(color, 5, Qt::SolidLine, Qt::RoundCap));
        p.drawArc(ringArc, 90 * 16, -static_cast<int>(std::lround(pct / 100.0 * 360 * 16)));
    }
    p.setFont(Theme::font(11, QFont::DemiBold));
    p.setPen(Theme::Text);
    p.drawText(ring, Qt::AlignCenter, QString::number(pct) + u'%');

    // Name + meta
    const double textX = tile.right() + 12;
    const double textW = ring.left() - 12 - textX;
    QFont nameFont = Theme::font(14, QFont::DemiBold);
    p.setFont(nameFont);
    p.setPen(Theme::Text);
    const QFontMetricsF nfm(nameFont);
    p.drawText(QRectF(textX, tile.top() - 1, textW, 19), Qt::AlignLeft | Qt::AlignVCenter,
               nfm.elidedText(m_volume.name, Qt::ElideRight, textW));
    QFont metaFont = Theme::font(12);
    p.setFont(metaFont);
    p.setPen(Theme::TextDim);
    QString meta = m_volume.fileSystem.isEmpty()
        ? kindLabel(m_volume.kind)
        : m_volume.fileSystem + QStringLiteral(" · ") + kindLabel(m_volume.kind);
    p.drawText(QRectF(textX, tile.top() + 19, textW, 17), Qt::AlignLeft | Qt::AlignVCenter,
               QFontMetricsF(metaFont).elidedText(meta, Qt::ElideRight, textW));

    // Usage bar
    const double barY = pad + 44 + 12;
    const QRectF bar(pad, barY, width() - 2 * pad, 5);
    p.setPen(Qt::NoPen);
    p.setBrush(Theme::Track);
    p.drawRoundedRect(bar, 2.5, 2.5);
    if (pct > 0) {
        p.setBrush(color);
        p.drawRoundedRect(QRectF(bar.left(), bar.top(), std::max(5.0, bar.width() * pct / 100.0), 5), 2.5,
                          2.5);
    }

    // "<b>493 GB</b> free of 931 GB"            "Almost full"
    const double rowY = barY + 5 + 8;
    const QRectF row(pad, rowY, width() - 2 * pad, 16);
    QString note = almostFull ? s.t("drives.almost_full") : QString();
    QFont noteFont = Theme::font(12);
    double noteW = 0;
    if (!note.isEmpty()) {
        p.setFont(noteFont);
        p.setPen(Theme::Warn);
        noteW = QFontMetricsF(noteFont).horizontalAdvance(note);
        p.drawText(row, Qt::AlignRight | Qt::AlignVCenter, note);
    }

    const QString tmpl = s.t("drives.free_of", {{"total", formatSize(m_volume.total)}});
    const qsizetype at = tmpl.indexOf(QStringLiteral("{free}"));
    const QString before = at >= 0 ? tmpl.left(at) : QString();
    const QString after = at >= 0 ? tmpl.mid(at + 6) : tmpl;
    const QString freeText = formatSize(m_volume.free);
    QFont plain = Theme::font(12);
    QFont bold = Theme::font(12, QFont::DemiBold);
    double x = row.left();
    const double maxX = row.right() - (noteW > 0 ? noteW + 8 : 0);
    auto run = [&](const QString& t, const QFont& f, const QColor& c) {
        if (t.isEmpty() || x >= maxX) return;
        p.setFont(f);
        p.setPen(c);
        const QFontMetricsF fm(f);
        const QString shown = fm.elidedText(t, Qt::ElideRight, maxX - x);
        p.drawText(QRectF(x, row.top(), maxX - x, row.height()), Qt::AlignLeft | Qt::AlignVCenter, shown);
        x += fm.horizontalAdvance(shown);
    };
    run(before, plain, Theme::TextSoft);
    run(freeText, bold, Theme::TextStrong);
    run(after, plain, Theme::TextSoft);
}

// --- FolderButton ---

FolderButton::FolderButton(QWidget* parent) : QAbstractButton(parent) {
    setCursor(Qt::PointingHandCursor);
    setAttribute(Qt::WA_Hover);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setFixedHeight(58);
}

void FolderButton::enterEvent(QEnterEvent* e) {
    m_hover = true;
    update();
    QAbstractButton::enterEvent(e);
}
void FolderButton::leaveEvent(QEvent* e) {
    m_hover = false;
    update();
    QAbstractButton::leaveEvent(e);
}

void FolderButton::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    auto& s = Strings::instance();

    const QRectF box = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    QPen dash(m_hover || hasFocus() ? QColor(0x4A, 0x56, 0x70) : QColor(0x2E, 0x37, 0x48), 1,
              Qt::CustomDashLine);
    dash.setDashPattern({4, 3});
    p.setPen(dash);
    p.setBrush(m_hover ? Theme::Card : Qt::transparent);
    p.drawRoundedRect(box, 12, 12);

    const QRectF tile(14, (height() - 36) / 2.0, 36, 36);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0x13, 0x18, 0x24));
    p.drawRoundedRect(tile, 9, 9);
    Icons::paint(p, Icon::Folder, QRectF(tile.center().x() - 8.5, tile.center().y() - 8.5, 17, 17),
                 Theme::Accent, 1.8);

    const double x = tile.right() + 12;
    const double w = width() - x - 40;
    p.setFont(Theme::font(13, QFont::DemiBold));
    p.setPen(Theme::Text);
    p.drawText(QRectF(x, tile.top() - 1, w, 19), Qt::AlignLeft | Qt::AlignVCenter, s.t("drives.folder"));
    p.setFont(Theme::font(12));
    p.setPen(Theme::TextDim);
    p.drawText(QRectF(x, tile.top() + 19, w, 17), Qt::AlignLeft | Qt::AlignVCenter,
               s.t("drives.folder_hint"));

    Icons::paint(p, Icon::ChevronRight, QRectF(width() - 30, (height() - 16) / 2.0, 16, 16),
                 QColor(0x6B, 0x75, 0x89), 2.0);
}

// --- DrivesPage ---

DrivesPage::DrivesPage(AppState* state, QWidget* parent) : QWidget(parent), m_state(state) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // Toolbar
    auto* toolbar = m_toolbar = makeBar(this, false);
    toolbar->setFixedHeight(44);
    auto* tl = new QHBoxLayout(toolbar);
    tl->setContentsMargins(16, 0, 8, 0);
    tl->setSpacing(10);
#ifdef Q_OS_MACOS
    // macOS shows the app's name in the menu bar and keeps Settings in the app
    // menu, so this bar is just the window's title bar.
    tl->addStretch();
#else
    tl->addWidget(new LogoMark(true));
    tl->addStretch();
    auto* settingsBtn = new IconButton(Icon::Settings, 32, 15);
    connect(settingsBtn, &QAbstractButton::clicked, this, &DrivesPage::settingsRequested);
    settingsBtn->setObjectName(QStringLiteral("settings"));
    tl->addWidget(settingsBtn);
#endif
    root->addWidget(toolbar);

    // Content
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* content = new QWidget;
    content->setAutoFillBackground(false);
    scroll->viewport()->setAutoFillBackground(false);
    auto* cl = new QVBoxLayout(content);
    cl->setContentsMargins(40, 20, 40, 20);
    cl->setSpacing(0);
    cl->addStretch(1);

    m_eyebrow = new QLabel;
    QFont eyebrowFont = Theme::font(11, QFont::DemiBold);
    eyebrowFont.setLetterSpacing(QFont::AbsoluteSpacing, 1.3);
    eyebrowFont.setCapitalization(QFont::AllUppercase);
    m_eyebrow->setFont(eyebrowFont);
    m_eyebrow->setStyleSheet(QStringLiteral("color: %1;").arg(Theme::css(Theme::Accent)));
    cl->addWidget(m_eyebrow);
    cl->addSpacing(6);

    m_title = new QLabel;
    QFont titleFont = Theme::font(22, QFont::Bold);
    titleFont.setLetterSpacing(QFont::PercentageSpacing, 98);
    m_title->setFont(titleFont);
    m_title->setStyleSheet(QStringLiteral("color: #FFFFFF;"));
    cl->addWidget(m_title);
    cl->addSpacing(18);

    m_error = new QLabel;
    m_error->setWordWrap(true);
    m_error->setFont(Theme::font(12));
    m_error->setStyleSheet(QStringLiteral("color: #FFB3B7; background: #1E1215; border: 1px solid #4A2A30; "
                                          "border-radius: 10px; padding: 9px 12px;"));
    m_error->hide();
    cl->addWidget(m_error);

    m_gridHost = new QWidget;
    m_grid = new QGridLayout(m_gridHost);
    m_grid->setContentsMargins(0, 0, 0, 0);
    m_grid->setHorizontalSpacing(10);
    m_grid->setVerticalSpacing(10);
    m_grid->setColumnStretch(0, 1);
    m_grid->setColumnStretch(1, 1);
    cl->addWidget(m_gridHost);
    cl->addSpacing(10);

    m_folderBtn = new FolderButton;
    connect(m_folderBtn, &QAbstractButton::clicked, this, &DrivesPage::chooseFolder);
    cl->addWidget(m_folderBtn);
    cl->addSpacing(14);

    // Protected-folders note: administrator rights (Windows), Full Disk Access (macOS)
    m_accessNote = new QFrame;
    m_accessNote->setObjectName(QStringLiteral("accessNote"));
    m_accessNote->setStyleSheet(QStringLiteral(
        "QFrame#accessNote { background: #15130E; border: 1px solid #3A3020; border-radius: 10px; }"));
    auto* al = new QHBoxLayout(m_accessNote);
    al->setContentsMargins(16, 14, 16, 14);
    al->setSpacing(12);
    auto* shield = new QLabel;
    shield->setPixmap(Icons::make(Icon::ShieldAlert, Theme::Warn, 18, 1.8).pixmap(18, 18));
    shield->setFixedSize(18, 18);
    al->addWidget(shield);
    m_accessText = new QLabel;
    m_accessText->setWordWrap(true);
    m_accessText->setFont(Theme::font(12));
    m_accessText->setStyleSheet(QStringLiteral("color: #D9CDB6; background: transparent; border: 0;"));
    al->addWidget(m_accessText, 1);
    m_accessBtn = new QPushButton;
    m_accessBtn->setProperty("kind", QStringLiteral("warn"));
    m_accessBtn->setIcon(Icons::make(Icon::Shield, QColor(0xF5, 0xD7, 0xA6), 13, 2.0));
    m_accessBtn->setIconSize(QSize(13, 13));
    m_accessBtn->setFixedHeight(30);
    m_accessBtn->setFont(Theme::font(12, QFont::DemiBold));
    m_accessBtn->setCursor(Qt::PointingHandCursor);
    connect(m_accessBtn, &QPushButton::clicked, this, &DrivesPage::accessFixRequested);
    al->addWidget(m_accessBtn);
    cl->addWidget(m_accessNote);

    cl->addStretch(1);
    scroll->setWidget(content);
    root->addWidget(scroll, 1);

    // Action bar
    auto* actions = makeBar(this, true);
    auto* bl = new QHBoxLayout(actions);
    bl->setContentsMargins(40, 12, 16, 12);
    bl->setSpacing(14);
    auto* labels = new QVBoxLayout;
    labels->setSpacing(1);
    m_readyLabel = new QLabel;
    m_readyLabel->setFont(Theme::font(11));
    m_readyLabel->setStyleSheet(QStringLiteral("color: #8E98AA;"));
    m_selectedLabel = new QLabel;
    m_selectedLabel->setFont(Theme::font(13, QFont::DemiBold));
    m_selectedLabel->setStyleSheet(QStringLiteral("color: #E6EAF2;"));
    m_selectedLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    labels->addWidget(m_readyLabel);
    labels->addWidget(m_selectedLabel);
    bl->addLayout(labels, 1);
    m_scanBtn = new QPushButton;
    m_scanBtn->setProperty("kind", QStringLiteral("primary"));
    m_scanBtn->setIcon(Icons::make(Icon::Search, Theme::OnAccent, 15, 2.2));
    m_scanBtn->setIconSize(QSize(15, 15));
    m_scanBtn->setFixedHeight(36);
    m_scanBtn->setFont(Theme::font(13, QFont::Bold));
    m_scanBtn->setStyleSheet(QStringLiteral("QPushButton { border-radius: 9px; padding: 0 18px; }"));
    m_scanBtn->setCursor(Qt::PointingHandCursor);
    connect(m_scanBtn, &QPushButton::clicked, this, &DrivesPage::startSelected);
    bl->addWidget(m_scanBtn);
    root->addWidget(actions);

    refresh();
}

void DrivesPage::refresh() {
    auto& s = Strings::instance();
    m_eyebrow->setText(s.t("drives.eyebrow"));
    m_title->setText(s.t("drives.select"));
    m_readyLabel->setText(s.t("drives.ready"));
    m_folderBtn->update();
    updateAccessNote();

    if (m_state->scanState() == ScanState::Error) {
        m_error->setText(s.t("errors.scan_failed", {{"message", m_state->scanError()}}));
        m_error->show();
    } else {
        m_error->hide();
    }

    for (DriveCard* card : m_cards) {
        m_grid->removeWidget(card);
        card->hide();
        card->deleteLater();
    }
    m_cards.clear();

    const QList<SystemInfo::Volume> vols = SystemInfo::volumes();
    int i = 0;
    for (const auto& v : vols) {
        auto* card = new DriveCard(v, m_gridHost);
        connect(card, &QAbstractButton::clicked, this, [this, root = v.rootPath] { toggle(root); });
        // Enter: scan just this drive.
        connect(card, &DriveCard::activated, this, [this, root = v.rootPath] { m_state->startScan(root); });
        m_grid->addWidget(card, i / 2, i % 2);
        m_cards.append(card);
        ++i;
    }

    // Keep the picked drives that are still there. The first time the page is
    // shown with nothing picked, default to the last scan's drives, else the
    // first (system) drive.
    QStringList kept;
    for (DriveCard* c : m_cards)
        if (m_selected.contains(c->volume().rootPath)) kept << c->volume().rootPath;
    if (!m_defaultPicked) {
        if (kept.isEmpty()) {
            for (const QString& target : m_state->targetPaths())
                for (DriveCard* c : m_cards)
                    if (QDir::cleanPath(c->volume().rootPath)
                        == QDir::cleanPath(QDir::fromNativeSeparators(target)))
                        kept << c->volume().rootPath;
        }
        if (kept.isEmpty() && !m_cards.isEmpty()) kept << m_cards.first()->volume().rootPath;
        m_defaultPicked = true;
    }
    m_selected = QSet<QString>(kept.begin(), kept.end());
    updateSelection();
}

void DrivesPage::updateAccessNote() {
    auto& s = Strings::instance();
    switch (SystemInfo::accessFix()) {
    case SystemInfo::AccessFix::None: m_accessNote->hide(); return;
    case SystemInfo::AccessFix::RestartAsAdmin:
        m_accessText->setText(s.t("admin.note"));
        m_accessBtn->setText(s.t("admin.restart"));
        break;
    case SystemInfo::AccessFix::GrantFullDiskAccess:
        m_accessText->setText(s.t("fda.note"));
        m_accessBtn->setText(s.t("fda.open"));
        break;
    }
    m_accessNote->show();
}

void DrivesPage::clearSelection() {
    m_selected.clear();
    m_defaultPicked = true;
    updateSelection();
}

void DrivesPage::toggle(const QString& rootPath) {
    if (m_selected.contains(rootPath))
        m_selected.remove(rootPath);
    else
        m_selected.insert(rootPath);
    updateSelection();
}

void DrivesPage::updateSelection() {
    for (DriveCard* c : m_cards) c->setSelected(m_selected.contains(c->volume().rootPath));
    updateActionBar();
}

QList<const SystemInfo::Volume*> DrivesPage::selectedVolumes() const {
    // In card order, so the scan and the chart follow the list.
    QList<const SystemInfo::Volume*> out;
    for (DriveCard* c : m_cards)
        if (m_selected.contains(c->volume().rootPath)) out << &c->volume();
    return out;
}

void DrivesPage::updateActionBar() {
    auto& s = Strings::instance();
    const auto sel = selectedVolumes();
    if (sel.size() == 1) {
        m_selectedLabel->setText(sel[0]->name + QStringLiteral(" · ") + formatSize(sel[0]->total));
        m_scanBtn->setText(s.t("drives.scan_button", {{"drive", sel[0]->shortName}}));
        m_scanBtn->setEnabled(true);
    } else if (sel.size() > 1) {
        QStringList names;
        qint64 total = 0;
        for (const auto* v : sel) {
            names << v->shortName;
            total += v->total;
        }
        m_selectedLabel->setText(names.join(QStringLiteral(", ")) + QStringLiteral(" · ")
                                 + formatSize(total));
        m_scanBtn->setText(s.t("drives.scan_many", {{"count", QString::number(sel.size())}}));
        m_scanBtn->setEnabled(true);
    } else {
        m_selectedLabel->setText(s.t(m_cards.isEmpty() ? "drives.none" : "drives.pick"));
        m_scanBtn->setText(s.t("toolbar.scan"));
        m_scanBtn->setEnabled(false);
    }
}

void DrivesPage::startSelected() {
    QStringList roots;
    for (const auto* v : selectedVolumes()) roots << v->rootPath;
    if (!roots.isEmpty()) m_state->startScan(roots);
}

void DrivesPage::chooseFolder() {
    const QString dir = QFileDialog::getExistingDirectory(this, Strings::instance().t("drives.folder"),
                                                          m_state->targetPath());
    if (!dir.isEmpty()) m_state->startScan(dir);
}
