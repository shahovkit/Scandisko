#include "ui/pages/scan_page.h"
#include "audio/ray_keys.h"
#include "core/app_types.h"
#include "core/file_types.h"
#include "core/scan_progress.h"
#include "i18n/strings.h"
#include "state/app_state.h"
#include "ui/chart/legend_widget.h"
#include "ui/chart/scan_dial.h"
#include "ui/controls/bar_frame.h"
#include "ui/controls/logo_mark.h"
#include "ui/controls/progress_line.h"
#include "ui/controls/pulse_dot.h"
#include "ui/layout_metrics.h"
#include "ui/style/theme.h"
#include <QDateTime>
#include <QDir>
#include <QFont>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

namespace {

QString compactCount(double n) {
    if (n >= 1e6) return QString::number(n / 1e6, 'f', 1) + u'M';
    if (n >= 1e4) return QString::number(n / 1e3, 'f', 1) + u'k';
    return QString::number(static_cast<qint64>(std::lround(n)));
}

QString clock(qint64 seconds) {
    const qint64 h = seconds / 3600, m = (seconds / 60) % 60, s = seconds % 60;
    if (h > 0) return QStringLiteral("%1:%2:%3").arg(h).arg(m, 2, 10, QChar(u'0')).arg(s, 2, 10, QChar(u'0'));
    return QStringLiteral("%1:%2").arg(m, 2, 10, QChar(u'0')).arg(s, 2, 10, QChar(u'0'));
}

} // namespace

ScanPage::ScanPage(AppState* state, QWidget* parent) : QWidget(parent), m_state(state) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    root->addWidget(m_toolbar = buildToolbar());
    m_line = new ProgressLine;
    root->addWidget(m_line);

    m_dial = new ScanDial;
    // The rays' timeline with music. Without music, or without the timeline,
    // the rays sparkle at random.
    RayKeys::instance().load(QStringLiteral(":/scan-keys.json"));

    // The dial takes the place the results chart will (placeDial()), and the
    // readouts sit over its foot, the animation playing on behind them.
    auto* stage = new QGridLayout;
    stage->setContentsMargins(0, 0, 0, 0);
    m_dialBox = new QVBoxLayout;
    m_dialBox->addWidget(m_dial);
    stage->addLayout(m_dialBox, 0, 0);
    QWidget* readouts = buildReadouts();
    stage->addWidget(readouts, 0, 0, Qt::AlignBottom);
    root->addLayout(stage, 1);
    readouts->raise();

    // One timer for everything that moves (the dial's), so each frame is one repaint.
    connect(m_dial, &ScanDial::frame, this, [this] {
        if (m_line->animating()) m_line->update();
        if (m_pulse->animating()) m_pulse->update();
    });

    m_tick.setInterval(1000);
    connect(&m_tick, &QTimer::timeout, this, &ScanPage::updateFromState);
    connect(m_state, &AppState::scanStateChanged, this, &ScanPage::syncMusic);
    connect(m_state, &AppState::stateChanged, this, &ScanPage::syncMusic);   // the setting

    syncMusic();
    updateFromState();
}

ScanPage::~ScanPage() = default;

QFrame* ScanPage::buildToolbar() {
    QFrame* toolbar = makeBarFrame(false);
    toolbar->setFixedHeight(44);
    auto* tl = new QHBoxLayout(toolbar);
    tl->setContentsMargins(16, 0, 8, 0);
    tl->setSpacing(10);
#ifndef Q_OS_MACOS   // macOS shows the app's name in the menu bar
    tl->addWidget(new LogoMark(true));
    tl->addSpacing(2);
    tl->addWidget(makeBarSeparator(14));
    tl->addSpacing(2);
#endif
    m_pulse = new PulseDot;
    tl->addWidget(m_pulse);
    tl->addSpacing(-2);
    m_title = new QLabel;
    m_title->setFont(Theme::font(13));
    m_title->setStyleSheet(Theme::textStyle(Theme::TextMuted));
    m_title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    tl->addWidget(m_title, 1);
    m_cancelBtn = new QPushButton;
    m_cancelBtn->setFixedHeight(30);
    m_cancelBtn->setFont(Theme::font(12, QFont::DemiBold));
    m_cancelBtn->setCursor(Qt::PointingHandCursor);
    connect(m_cancelBtn, &QPushButton::clicked, m_state, &AppState::cancelScan);
    tl->addWidget(m_cancelBtn);
    return toolbar;
}

QWidget* ScanPage::buildReadouts() {
    auto* body = new QVBoxLayout;
    body->setContentsMargins(24, 0, 24, 20);
    body->setSpacing(0);

    m_scanStatus = new QLabel;
    m_scanStatus->setAlignment(Qt::AlignCenter);
    m_scanStatus->setTextFormat(Qt::RichText);
    m_scanStatus->setFont(Theme::font(13));
    m_scanStatus->setStyleSheet(Theme::textStyle(Theme::TextMuted));
    body->addWidget(m_scanStatus);
    body->addSpacing(10);

    m_path = new QLabel;
    m_path->setFont(Theme::monoFont(11));
    m_path->setStyleSheet(
        QStringLiteral("color: %1; background: %2; border: 1px solid %3; "
                       "border-radius: 7px; padding: 5px 12px;")
            .arg(Theme::css(Theme::TextSecondary), Theme::css(Theme::Card), Theme::css(Theme::PanelBorder)));
    m_path->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    m_path->setMaximumWidth(600);
    m_path->setAlignment(Qt::AlignCenter);
    body->addWidget(m_path, 0, Qt::AlignHCenter);
    body->addSpacing(14);
    body->addWidget(buildStats());

    auto* readouts = new QWidget;
    readouts->setLayout(body);
    return readouts;
}

QFrame* ScanPage::buildStats() {
    auto* stats = new QFrame;
    stats->setObjectName(QStringLiteral("stats"));
    stats->setStyleSheet(
        QStringLiteral("QFrame#stats { background: %1; border: 1px solid %2; border-radius: 12px; }"
                       "QFrame#cell { background: transparent; border: 0; border-left: 1px solid %2; }"
                       "QFrame#cell0 { background: transparent; border: 0; }")
            .arg(Theme::css(Theme::Card), Theme::css(Theme::PanelBorder)));
    auto* sl = new QHBoxLayout(stats);
    sl->setContentsMargins(1, 1, 1, 1);
    sl->setSpacing(0);
    QFont cap = Theme::font(10, QFont::DemiBold);
    cap.setCapitalization(QFont::AllUppercase);
    cap.setLetterSpacing(QFont::AbsoluteSpacing, 0.8);
    for (int i = 0; i < 4; ++i) {
        auto* cell = new QFrame;
        cell->setObjectName(i == 0 ? QStringLiteral("cell0") : QStringLiteral("cell"));
        auto* cl = new QVBoxLayout(cell);
        cl->setContentsMargins(16, 9, 16, 10);
        cl->setSpacing(3);
        m_statCaption[i] = new QLabel;
        m_statCaption[i]->setFont(cap);
        m_statCaption[i]->setStyleSheet(Theme::textStyle(Theme::TextDim));
        m_statValue[i] = new QLabel;
        m_statValue[i]->setFont(Theme::font(17, QFont::Bold));
        m_statValue[i]->setStyleSheet(Theme::textStyle(Theme::Text));
        m_statValue[i]->setTextFormat(Qt::RichText);
        cl->addWidget(m_statCaption[i]);
        cl->addWidget(m_statValue[i]);
        sl->addWidget(cell, 1);
    }
    return stats;
}

void ScanPage::showEvent(QShowEvent* e) {
    QWidget::showEvent(e);
    m_tick.start();
    m_dial->setAnimating(true);
    m_pulse->setAnimating(true);
    updateFromState();
}

void ScanPage::hideEvent(QHideEvent* e) {
    QWidget::hideEvent(e);
    m_tick.stop();
    m_dial->setAnimating(false);
    m_line->setAnimating(false);
    m_pulse->setAnimating(false);
}

void ScanPage::syncMusic() {
    const ScanState state = m_state->scanState();
    const bool on = m_state->scanMusic();
    m_dial->setMusic(on ? &m_music : nullptr);
    if (on && (state == ScanState::Scanning || state == ScanState::Building))
        m_music.start();
    else
        m_music.stop();   // fades out; nothing if it isn't playing
}

void ScanPage::resizeEvent(QResizeEvent* e) {
    QWidget::resizeEvent(e);
    placeDial();
    updatePathText();
}

// Where the results page draws its chart (ChartFrame), less the progress line
// that only this page has above it.
void ScanPage::placeDial() {
    const int legend = LegendWidget::reservedHeight(width() - ChartFrame::Left - ChartFrame::Right);
    m_dialBox->setContentsMargins(ChartFrame::Left, ChartFrame::Top - m_line->height(), ChartFrame::Right,
                                  ChartFrame::LegendGap + legend + ChartFrame::Bottom
                                      + ChartFrame::StatusBar);
}

void ScanPage::updatePathText() {
    const int maxW = std::min(600, width() - 48) - 26;
    m_path->setText(m_path->fontMetrics().elidedText(m_fullPath, Qt::ElideMiddle, std::max(0, maxW)));
    m_path->setToolTip(m_fullPath);
    m_path->setVisible(!m_fullPath.isEmpty());
}

void ScanPage::updateFromState() {
    auto& s = Strings::instance();
    const ScanProgress pr = m_state->progress();
    const bool building = m_state->scanState() == ScanState::Building || pr.phase == ScanPhase::Finalizing;

    m_title->setText(s.t("scan.title", {{"name", m_state->targetLabel()}}));
    m_cancelBtn->setText(s.t("toolbar.cancel"));
    m_statCaption[0]->setText(s.t("scan.items"));
    m_statCaption[1]->setText(s.t("scan.accounted"));
    m_statCaption[2]->setText(s.t("scan.elapsed"));
    m_statCaption[3]->setText(s.t("scan.throughput"));

    const double fraction = pr.percent >= 0 ? std::clamp(pr.percent, 0.0, 1.0) : -1.0;
    m_line->setProgress(fraction);
    m_line->setAnimating(isVisible() && fraction < 0);
    m_dial->setProgress(fraction);

    QString sub;
    if (pr.estimatedTotalBytes > 0)
        sub = s.t(
            "progress.accounted",
            {{"accounted", formatSize(pr.bytesAccounted)}, {"total", formatSize(pr.estimatedTotalBytes)}});
    else
        sub = formatSize(pr.bytesAccounted);

    const QString label = s.t(building ? "progress.building_chart" : "progress.scanning_items");
    const QString amount = building ? QStringLiteral("100%")
        : fraction >= 0             ? QString::number(static_cast<int>(fraction * 100)) + u'%'
                                    : compactCount(pr.itemsProcessed);
    m_scanStatus->setText(
        QStringLiteral("%1 &nbsp; <span style=\"color:%4; font-weight:700;\">%2</span> &nbsp;·&nbsp; %3")
            .arg(label.toHtmlEscaped(), amount.toHtmlEscaped(), sub.toHtmlEscaped(),
                 Theme::css(Theme::TextBright)));

    m_fullPath = QDir::toNativeSeparators(pr.currentPath);
    updatePathText();

    qint64 elapsedMs = 0;
    if (m_state->scanStartTime() > 0)
        elapsedMs = QDateTime::currentMSecsSinceEpoch() - m_state->scanStartTime();
    const double perSec = elapsedMs > 500 ? pr.itemsProcessed * 1000.0 / elapsedMs : 0.0;

    m_statValue[0]->setText(Strings::instance().locale().toString(pr.itemsProcessed));
    m_statValue[1]->setText(formatSize(pr.bytesAccounted));
    m_statValue[2]->setText(clock(elapsedMs / 1000));
    m_statValue[3]->setText(compactCount(perSec)
                            + QStringLiteral("<span style=\"font-size:12px; font-weight:500; color:%1;\"> ")
                                  .arg(Theme::css(Theme::TextMuted))
                            + s.t("scan.per_sec") + QStringLiteral("</span>"));
}
