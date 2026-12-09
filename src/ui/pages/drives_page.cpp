#include "ui/pages/drives_page.h"
#include "core/app_types.h"
#include "core/file_types.h"
#include "i18n/strings.h"
#include "platform/system_info.h"
#include "state/app_state.h"
#include "ui/controls/bar_frame.h"
#include "ui/controls/drive_card.h"
#include "ui/controls/folder_button.h"
#include "ui/controls/icon_button.h"
#include "ui/controls/logo_mark.h"
#include "ui/style/icons.h"
#include "ui/style/theme.h"
#include <QDir>
#include <QFileDialog>
#include <QFont>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>
#include <utility>

DrivesPage::DrivesPage(AppState* state, QWidget* parent) : QWidget(parent), m_state(state) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    root->addWidget(m_toolbar = buildToolbar());
    root->addWidget(buildContent(), 1);
    root->addWidget(buildActionBar());
    refresh();
}

QFrame* DrivesPage::buildToolbar() {
    QFrame* toolbar = makeBarFrame(false, this);
    toolbar->setFixedHeight(44);
    auto* tl = new QHBoxLayout(toolbar);
    tl->setContentsMargins(16, 0, 8, 0);
    tl->setSpacing(10);
#ifdef Q_OS_MACOS
    // macOS shows the app's name in the menu bar and keeps Settings in its own
    // menu there, so this bar is just the window's title bar.
    tl->addStretch();
#else
    tl->addWidget(new LogoMark(true));
    tl->addStretch();
    auto* settingsBtn = new IconButton(Icon::Settings, 32, 15);
    connect(settingsBtn, &QAbstractButton::clicked, this, &DrivesPage::settingsRequested);
    settingsBtn->setObjectName(QStringLiteral("settings"));
    tl->addWidget(settingsBtn);
#endif
    return toolbar;
}

QWidget* DrivesPage::buildContent() {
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
    m_eyebrow->setStyleSheet(Theme::textStyle(Theme::Accent));
    cl->addWidget(m_eyebrow);
    cl->addSpacing(6);

    m_title = new QLabel;
    QFont titleFont = Theme::font(22, QFont::Bold);
    titleFont.setLetterSpacing(QFont::PercentageSpacing, 98);
    m_title->setFont(titleFont);
    m_title->setStyleSheet(Theme::textStyle(Theme::TextStrong));
    cl->addWidget(m_title);
    cl->addSpacing(18);

    m_error = new QLabel;
    m_error->setWordWrap(true);
    m_error->setFont(Theme::font(12));
    m_error->setStyleSheet(
        QStringLiteral(
            "color: %1; background: %2; border: 1px solid %3; border-radius: 10px; padding: 9px 12px;")
            .arg(Theme::css(Theme::ErrorText), Theme::css(Theme::ErrorFill), Theme::css(Theme::ErrorBorder)));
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
    cl->addWidget(buildAccessNote());

    cl->addStretch(1);
    scroll->setWidget(content);
    return scroll;
}

QFrame* DrivesPage::buildAccessNote() {
    m_accessNote = new QFrame;
    m_accessNote->setObjectName(QStringLiteral("accessNote"));
    m_accessNote->setStyleSheet(
        QStringLiteral("QFrame#accessNote { background: %1; border: 1px solid %2; border-radius: 10px; }")
            .arg(Theme::css(Theme::NoteFill), Theme::css(Theme::NoteBorder)));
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
    m_accessText->setStyleSheet(
        QStringLiteral("color: %1; background: transparent; border: 0;").arg(Theme::css(Theme::NoteText)));
    al->addWidget(m_accessText, 1);
    m_accessBtn = new QPushButton;
    m_accessBtn->setProperty("kind", QStringLiteral("warn"));
    m_accessBtn->setIcon(Icons::make(Icon::Shield, Theme::WarnText, 13, 2.0));
    m_accessBtn->setIconSize(QSize(13, 13));
    m_accessBtn->setFixedHeight(30);
    m_accessBtn->setFont(Theme::font(12, QFont::DemiBold));
    m_accessBtn->setCursor(Qt::PointingHandCursor);
    connect(m_accessBtn, &QPushButton::clicked, this, &DrivesPage::accessFixRequested);
    al->addWidget(m_accessBtn);
    return m_accessNote;
}

QFrame* DrivesPage::buildActionBar() {
    QFrame* actions = makeBarFrame(true, this);
    auto* bl = new QHBoxLayout(actions);
    bl->setContentsMargins(40, 12, 16, 12);
    bl->setSpacing(14);
    auto* labels = new QVBoxLayout;
    labels->setSpacing(1);
    m_readyLabel = new QLabel;
    m_readyLabel->setFont(Theme::font(11));
    m_readyLabel->setStyleSheet(Theme::textStyle(Theme::TextDim));
    m_selectedLabel = new QLabel;
    m_selectedLabel->setFont(Theme::font(13, QFont::DemiBold));
    m_selectedLabel->setStyleSheet(Theme::textStyle(Theme::Text));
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
    return actions;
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

    for (DriveCard* card : std::as_const(m_cards)) {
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
    for (DriveCard* c : std::as_const(m_cards))
        if (m_selected.contains(c->volume().rootPath)) kept << c->volume().rootPath;
    if (!m_defaultPicked) {
        if (kept.isEmpty()) {
            const QStringList targets = m_state->targetPaths();
            for (const QString& target : targets)
                for (DriveCard* c : std::as_const(m_cards))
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
    for (DriveCard* c : std::as_const(m_cards)) c->setSelected(m_selected.contains(c->volume().rootPath));
    updateActionBar();
}

QList<const SystemInfo::Volume*> DrivesPage::selectedVolumes() const {
    // In card order, so the scan and the chart follow the list.
    QList<const SystemInfo::Volume*> out;
    for (DriveCard* c : std::as_const(m_cards))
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
    const QList<const SystemInfo::Volume*> volumes = selectedVolumes();
    for (const auto* v : volumes) roots << v->rootPath;
    if (!roots.isEmpty()) m_state->startScan(roots);
}

void DrivesPage::chooseFolder() {
    const QString dir = QFileDialog::getExistingDirectory(this, Strings::instance().t("drives.folder"),
                                                          m_state->targetPath());
    if (!dir.isEmpty()) m_state->startScan(dir);
}
