#include "scan_page.h"
#include "icons.h"
#include "theme.h"
#include "charts/chart_colors.h"
#include "i18n/strings.h"
#include "state/app_state.h"
#include <QDateTime>
#include <QDir>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>
#include <cmath>

namespace {

constexpr double Pi = 3.14159265358979323846;

QPointF polar(QPointF c, double r, double a) {
    const double t = a - Pi / 2.0;
    return {c.x() + r * std::cos(t), c.y() + r * std::sin(t)};
}

QLocale numberLocale() {
    return Strings::instance().language() == QLatin1String("ru") ? QLocale(QLocale::Russian)
                                                                 : QLocale(QLocale::English);
}

QString compactCount(double n) {
    if (n >= 1e6) return QString::number(n / 1e6, 'f', 1) + u'M';
    if (n >= 1e4) return QString::number(n / 1e3, 'f', 1) + u'k';
    return QString::number(static_cast<qint64>(std::lround(n)));
}

QString clock(qint64 seconds) {
    const qint64 h = seconds / 3600, m = (seconds / 60) % 60, s = seconds % 60;
    if (h > 0)
        return QStringLiteral("%1:%2:%3").arg(h).arg(m, 2, 10, QChar('0')).arg(s, 2, 10, QChar('0'));
    return QStringLiteral("%1:%2").arg(m, 2, 10, QChar('0')).arg(s, 2, 10, QChar('0'));
}

} // namespace

// --- ScanDial ---

ScanDial::ScanDial(QWidget* parent) : QWidget(parent) {
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_anim.setInterval(16);
    connect(&m_anim, &QTimer::timeout, this, qOverload<>(&QWidget::update));
    m_clock.start();
}

void ScanDial::setProgress(double fraction) {
    if (m_progress == fraction) return;
    m_progress = fraction;
    update();
}

void ScanDial::setTexts(const QString& label, const QString& big, const QString& bigSuffix,
                        const QString& sub) {
    m_label = label;
    m_big = big;
    m_bigSuffix = bigSuffix;
    m_sub = sub;
    update();
}

void ScanDial::setAnimating(bool on) {
    if (on) m_anim.start();
    else m_anim.stop();
}

void ScanDial::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const double side = std::min(width(), height());
    const double s = side / 600.0;
    const QPointF c(width() / 2.0, height() / 2.0);

    // Ticks: lit up to the progress
    const QColor dim(0x22, 0x2A, 0x38), dimMajor(0x3A, 0x44, 0x58);
    for (int i = 0; i < 120; ++i) {
        const double a = i / 120.0 * 2 * Pi;
        const bool major = i % 10 == 0;
        const bool lit = m_progress >= 0 && i / 120.0 < m_progress;
        p.setPen(QPen(lit ? Theme::Accent : (major ? dimMajor : dim), 1.5 * std::max(0.8, s)));
        p.drawLine(polar(c, 270 * s, a), polar(c, (major ? 286 : 280) * s, a));
    }

    // Empty ring tracks
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(0x11, 0x15, 0x1D), 62 * s));
    p.drawEllipse(c, 145 * s, 145 * s);
    p.setPen(QPen(QColor(0x0F, 0x13, 0x1A), 54 * s));
    p.drawEllipse(c, 207 * s, 207 * s);

    // Rotating sweep (2.6 s per turn)
    const double turn = std::fmod(m_clock.elapsed() / 2600.0, 1.0);
    const double r = 250 * s;
    QPen sweepPen(QColor(255, 255, 255, 128), 2.5 * std::max(0.8, s), Qt::SolidLine, Qt::RoundCap);
    p.setPen(sweepPen);
    const QRectF arcRect(c.x() - r, c.y() - r, 2 * r, 2 * r);
    const int startDeg16 = static_cast<int>(std::lround((90 - turn * 360) * 16));
    p.drawArc(arcRect, startDeg16, -static_cast<int>(0.9 * 180 / Pi * 16));

    // Center disc
    const double R = 108 * s;
    QRadialGradient disc(QPointF(c.x(), c.y() - 0.2 * R), 1.09 * R);
    disc.setColorAt(0, QColor(0x15, 0x1A, 0x25));
    disc.setColorAt(1, QColor(0x0D, 0x11, 0x18));
    p.setPen(Qt::NoPen);
    p.setBrush(disc);
    p.drawEllipse(c, R, R);
    p.setPen(QPen(QColor(0x1E, 0x25, 0x33), 1));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(c, R - 0.5, R - 0.5);

    const double fs = std::clamp(s * 1.2, 0.7, 1.6);
    QFont fLabel = Theme::font(std::max(9, int(std::lround(12 * fs))));
    QFont fBig = Theme::font(std::max(20, int(std::lround(38 * fs))), QFont::Bold);
    fBig.setLetterSpacing(QFont::PercentageSpacing, 96);
    QFont fSuffix = Theme::font(std::max(12, int(std::lround(20 * fs))), QFont::Bold);
    const QFontMetricsF mL(fLabel), mB(fBig), mX(fSuffix);
    const double h = mL.height() * 2 + mB.height() + 4;
    double y = c.y() - h / 2.0;
    const double w = 2 * R * 0.85;

    p.setFont(fLabel);
    p.setPen(Theme::TextMuted);
    p.drawText(QRectF(c.x() - w / 2, y, w, mL.height()), Qt::AlignCenter,
               mL.elidedText(m_label, Qt::ElideRight, w));
    y += mL.height() + 2;

    const double bigW = mB.horizontalAdvance(m_big);
    const double sufW = m_bigSuffix.isEmpty() ? 0 : mX.horizontalAdvance(m_bigSuffix);
    double x = c.x() - (bigW + sufW) / 2.0;
    p.setFont(fBig);
    p.setPen(Theme::TextStrong);
    p.drawText(QPointF(x, y + mB.ascent()), m_big);
    if (!m_bigSuffix.isEmpty()) {
        p.setFont(fSuffix);
        p.setPen(Theme::TextMuted);
        p.drawText(QPointF(x + bigW, y + mB.ascent()), m_bigSuffix);
    }
    y += mB.height() + 2;

    p.setFont(fLabel);
    p.setPen(Theme::TextFaint);
    p.drawText(QRectF(c.x() - w / 2, y, w, mL.height()), Qt::AlignCenter,
               mL.elidedText(m_sub, Qt::ElideRight, w));
}

// --- ProgressLine ---

ProgressLine::ProgressLine(QWidget* parent) : QWidget(parent) {
    setFixedHeight(2);
    m_anim.setInterval(16);
    connect(&m_anim, &QTimer::timeout, this, qOverload<>(&QWidget::update));
    m_clock.start();
}

void ProgressLine::setProgress(double fraction) {
    m_progress = fraction;
    update();
}

void ProgressLine::setAnimating(bool on) {
    if (on) m_anim.start();
    else m_anim.stop();
}

void ProgressLine::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.fillRect(rect(), QColor(0x14, 0x19, 0x25));
    if (m_progress >= 0) {
        const int w = static_cast<int>(width() * std::clamp(m_progress, 0.0, 1.0));
        p.fillRect(QRect(0, 0, w, height()), Theme::Accent);
    } else {
        const double t = std::fmod(m_clock.elapsed() / 1400.0, 1.0);
        const int segW = width() / 4;
        const int x = static_cast<int>((width() + segW) * t) - segW;
        p.fillRect(QRect(x, 0, segW, height()), Theme::Accent);
    }
}

// --- PulseDot ---

PulseDot::PulseDot(QWidget* parent) : QWidget(parent) {
    setFixedSize(7, 7);
    m_anim.setInterval(33);
    connect(&m_anim, &QTimer::timeout, this, qOverload<>(&QWidget::update));
    m_clock.start();
}

void PulseDot::setAnimating(bool on) {
    if (on) m_anim.start();
    else m_anim.stop();
}

void PulseDot::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const double t = std::fmod(m_clock.elapsed() / 1600.0, 1.0);
    const double opacity = 0.35 + 0.65 * (0.5 + 0.5 * std::cos(t * 2 * Pi));
    p.setOpacity(m_anim.isActive() ? opacity : 1.0);
    p.setPen(Qt::NoPen);
    p.setBrush(Theme::Accent);
    p.drawEllipse(rect());
}

// --- ScanPage ---

ScanPage::ScanPage(AppState* state, QWidget* parent)
    : QWidget(parent), m_state(state)
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto* toolbar = m_toolbar = new QFrame;
    toolbar->setObjectName(QStringLiteral("bar"));
    toolbar->setStyleSheet(QStringLiteral("QFrame#bar { background: #090C11; border: 0; border-bottom: 1px solid #1A202B; }"));
    toolbar->setFixedHeight(44);
    auto* tl = new QHBoxLayout(toolbar);
    tl->setContentsMargins(16, 0, 8, 0);
    tl->setSpacing(10);
#ifndef Q_OS_MACOS   // macOS shows the app's name in the menu bar
    tl->addWidget(new LogoMark(true));
    auto* sep = new QWidget;
    sep->setFixedSize(1, 14);
    sep->setStyleSheet(QStringLiteral("background: #2A3242;"));
    tl->addSpacing(2);
    tl->addWidget(sep);
    tl->addSpacing(2);
#endif
    m_pulse = new PulseDot;
    tl->addWidget(m_pulse);
    tl->addSpacing(-2);
    m_title = new QLabel;
    m_title->setFont(Theme::font(13));
    m_title->setStyleSheet(QStringLiteral("color: #9AA4B5;"));
    m_title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    tl->addWidget(m_title, 1);
    m_cancelBtn = new QPushButton;
    m_cancelBtn->setFixedHeight(30);
    m_cancelBtn->setFont(Theme::font(12, QFont::DemiBold));
    m_cancelBtn->setCursor(Qt::PointingHandCursor);
    connect(m_cancelBtn, &QPushButton::clicked, m_state, &AppState::cancelScan);
    tl->addWidget(m_cancelBtn);
    root->addWidget(toolbar);

    m_line = new ProgressLine;
    root->addWidget(m_line);

    auto* body = new QVBoxLayout;
    body->setContentsMargins(24, 8, 24, 20);
    body->setSpacing(0);

    m_dial = new ScanDial;
    body->addWidget(m_dial, 1);
    body->addSpacing(10);

    m_path = new QLabel;
    m_path->setFont(Theme::monoFont(11));
    m_path->setStyleSheet(QStringLiteral(
        "color: #AEB7C6; background: #0F131B; border: 1px solid #1C2230; border-radius: 7px; padding: 5px 12px;"));
    m_path->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    m_path->setMaximumWidth(600);
    m_path->setAlignment(Qt::AlignCenter);
    body->addWidget(m_path, 0, Qt::AlignHCenter);
    body->addSpacing(14);

    auto* stats = new QFrame;
    stats->setObjectName(QStringLiteral("stats"));
    stats->setStyleSheet(QStringLiteral(
        "QFrame#stats { background: #0F131B; border: 1px solid #1C2230; border-radius: 12px; }"
        "QFrame#cell { background: transparent; border: 0; border-left: 1px solid #1C2230; }"
        "QFrame#cell0 { background: transparent; border: 0; }"));
    auto* sl = new QHBoxLayout(stats);
    sl->setContentsMargins(1, 1, 1, 1);
    sl->setSpacing(0);
    for (int i = 0; i < 4; ++i) {
        auto* cell = new QFrame;
        cell->setObjectName(i == 0 ? QStringLiteral("cell0") : QStringLiteral("cell"));
        auto* cl = new QVBoxLayout(cell);
        cl->setContentsMargins(16, 9, 16, 10);
        cl->setSpacing(3);
        m_statCaption[i] = new QLabel;
        QFont cap = Theme::font(10, QFont::DemiBold);
        cap.setCapitalization(QFont::AllUppercase);
        cap.setLetterSpacing(QFont::AbsoluteSpacing, 0.8);
        m_statCaption[i]->setFont(cap);
        m_statCaption[i]->setStyleSheet(QStringLiteral("color: #8E98AA;"));
        m_statValue[i] = new QLabel;
        m_statValue[i]->setFont(Theme::font(17, QFont::Bold));
        m_statValue[i]->setStyleSheet(QStringLiteral("color: #E6EAF2;"));
        m_statValue[i]->setTextFormat(Qt::RichText);
        cl->addWidget(m_statCaption[i]);
        cl->addWidget(m_statValue[i]);
        sl->addWidget(cell, 1);
    }
    body->addWidget(stats);
    root->addLayout(body, 1);

    m_tick.setInterval(1000);
    connect(&m_tick, &QTimer::timeout, this, &ScanPage::updateFromState);

    updateFromState();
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

void ScanPage::resizeEvent(QResizeEvent* e) {
    QWidget::resizeEvent(e);
    updatePathText();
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
    const bool building = m_state->scanState() == ScanState::Building
                          || pr.phase == ScanPhase::Finalizing;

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
        sub = s.t("progress.accounted", {{"accounted", formatSize(pr.bytesAccounted)},
                                         {"total", formatSize(pr.estimatedTotalBytes)}});
    else
        sub = formatSize(pr.bytesAccounted);

    if (building) {
        m_dial->setTexts(s.t("progress.building_chart"), QStringLiteral("100"), QStringLiteral("%"), sub);
    } else if (fraction >= 0) {
        m_dial->setTexts(s.t("progress.scanning_items"),
                         QString::number(static_cast<int>(fraction * 100)), QStringLiteral("%"), sub);
    } else {
        m_dial->setTexts(s.t("progress.scanning_items"), compactCount(pr.itemsProcessed), QString(), sub);
    }

    m_fullPath = QDir::toNativeSeparators(pr.currentPath);
    updatePathText();

    qint64 elapsedMs = 0;
    if (m_state->scanStartTime() > 0)
        elapsedMs = QDateTime::currentMSecsSinceEpoch() - m_state->scanStartTime();
    const double perSec = elapsedMs > 500 ? pr.itemsProcessed * 1000.0 / elapsedMs : 0.0;

    m_statValue[0]->setText(numberLocale().toString(pr.itemsProcessed));
    m_statValue[1]->setText(formatSize(pr.bytesAccounted));
    m_statValue[2]->setText(clock(elapsedMs / 1000));
    m_statValue[3]->setText(compactCount(perSec)
                            + QStringLiteral("<span style=\"font-size:12px; font-weight:500; color:#9AA4B5;\"> ")
                            + s.t("scan.per_sec") + QStringLiteral("</span>"));
}
