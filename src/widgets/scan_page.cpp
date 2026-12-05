#include "scan_page.h"
#include "icons.h"
#include "theme.h"
#include "charts/chart_colors.h"
#include "ray_keys.h"
#include "ray_tuner.h"
#include "charts/disco_ball.h"
#include "results_page.h"
#include "i18n/strings.h"
#include "state/app_state.h"
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QPushButton>
#include <QRandomGenerator>
#include <QShortcut>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <iterator>


namespace {

constexpr double Pi = 3.14159265358979323846;

QPointF polar(QPointF c, double r, double a) {
    const double t = a - Pi / 2.0;
    return {c.x() + r * std::cos(t), c.y() + r * std::sin(t)};
}

// The result chart's rings (view box units), so the flashes land where its blocks will.
constexpr double FlashRings[4][2] = {{110, 160}, {164, 208}, {212, 246}, {250, 280}};

void arcTo(QPainterPath& path, QPointF c, double r, double from, double to) {
    const QRectF rect(c.x() - r, c.y() - r, 2 * r, 2 * r);
    path.arcTo(rect, -(from - Pi / 2.0) * 180.0 / Pi, -(to - from) * 180.0 / Pi);
}

// A ring block with rounded corners, like the result chart draws.
QPainterPath ringBlock(QPointF c, double r0, double r1, double a0, double a1, double corner) {
    QPainterPath path;
    const double cr = std::min({corner, (r1 - r0) / 2.0, (a1 - a0) * r0 / 2.0});
    if (cr < 1.0) {
        path.moveTo(polar(c, r1, a0));
        arcTo(path, c, r1, a0, a1);
        path.lineTo(polar(c, r0, a1));
        arcTo(path, c, r0, a1, a0);
        path.closeSubpath();
        return path;
    }
    const double d1 = cr / r1, d0 = cr / r0;
    path.moveTo(polar(c, r1, a0 + d1));
    arcTo(path, c, r1, a0 + d1, a1 - d1);
    path.quadTo(polar(c, r1, a1), polar(c, r1 - cr, a1));
    path.lineTo(polar(c, r0 + cr, a1));
    path.quadTo(polar(c, r0, a1), polar(c, r0, a1 - d0));
    arcTo(path, c, r0, a1 - d0, a0 + d0);
    path.quadTo(polar(c, r0, a0), polar(c, r0 + cr, a0));
    path.lineTo(polar(c, r1 - cr, a0));
    path.quadTo(polar(c, r1, a0), polar(c, r1, a0 + d1));
    path.closeSubpath();
    return path;
}

QColor withAlpha(QColor c, double a) {
    c.setAlphaF(std::clamp(a, 0.0, 1.0));
    return c;
}

QColor mixed(const QColor& a, const QColor& b, double t) {
    return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t,
                            a.greenF() + (b.greenF() - a.greenF()) * t,
                            a.blueF() + (b.blueF() - a.blueF()) * t);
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

// --- Lit blocks: the rays and the sunburst blocks they light ---

namespace {

const QColor White(255, 255, 255), Shadow(0x0B, 0x0F, 0x18);

// A faint wedge of light from the ball out to radius `r0`.
QPainterPath beamPath(QPointF c, double s, double a0, double a1, double r0) {
    const double rb = 96 * s, narrow = (a1 - a0) * 0.3;
    QPainterPath beam;
    beam.moveTo(polar(c, rb, a0 + narrow));
    beam.lineTo(polar(c, r0, a0));
    arcTo(beam, c, r0, a0, a1);
    beam.lineTo(polar(c, rb, a1 - narrow));
    beam.closeSubpath();
    return beam;
}

void paintBeam(QPainter& p, QPointF c, double s, double a0, double a1, double r0,
               const QColor& color, double env) {
    const double rb = 96 * s;
    QRadialGradient ray(c, r0);
    ray.setColorAt(rb / r0, withAlpha(mixed(color, White, 0.5), 0));
    ray.setColorAt(1, withAlpha(mixed(color, White, 0.3), 0.22 * env));
    p.setPen(Qt::NoPen);
    p.setBrush(ray);
    p.drawPath(beamPath(c, s, a0, a1, r0));
}

// A sunburst block on `ring` caught by the light, `env` (0..1) of the way on:
// a soft glow, lit where the ray lands, shaded toward its outer edge. In
// layers, so a ray can be drawn once and kept (ScanDial::RaySprite).

QPainterPath litBlockPath(QPointF c, double s, int ring, double a0, double a1, double grow = 0) {
    const double r0 = FlashRings[ring][0] * s, r1 = FlashRings[ring][1] * s, g = grow * s;
    return ringBlock(c, r0 - g, r1 + g, a0 - g / r0, a1 + g / r0, 6 * s + g);
}

// Glow: two faint, slightly larger copies behind the block. Filled rather
// than stroked with a wide pen, which costs far more to draw.
void paintBlockGlow(QPainter& p, QPointF c, double s, int ring, double a0, double a1,
                    const QColor& color, double env) {
    p.setPen(Qt::NoPen);
    for (const auto& [grow, alpha] : {std::pair{5.0, 0.10}, std::pair{2.0, 0.22}}) {
        p.setBrush(withAlpha(color, alpha * env));
        p.drawPath(litBlockPath(c, s, ring, a0, a1, grow));
    }
}

// The block itself: `env` sets how opaque it is, `whiten` how far its inner
// edge goes toward white (both `env` when drawn afresh).
void paintBlockFill(QPainter& p, QPointF c, double s, int ring, double a0, double a1,
                    const QColor& color, double env, double whiten) {
    const double r0 = FlashRings[ring][0] * s, r1 = FlashRings[ring][1] * s;
    QRadialGradient fill(c, r1);
    fill.setColorAt(r0 / r1, withAlpha(mixed(color, White, 0.55 * whiten), env));
    fill.setColorAt((r0 + (r1 - r0) * 0.35) / r1, withAlpha(color, env));
    fill.setColorAt(1, withAlpha(mixed(color, Shadow, 0.55), 0.9 * env));
    p.setPen(Qt::NoPen);
    p.setBrush(fill);
    p.drawPath(litBlockPath(c, s, ring, a0, a1));
}

// What whitening the inner edge adds to the block at full strength, as colour
// to add (opaque, so its colour is the amount): scaled by env², it turns
// paintBlockFill(.., env, 0) into paintBlockFill(.., env, env).
void paintBlockWhitening(QPainter& p, QPointF c, double s, int ring, double a0, double a1,
                         const QColor& color) {
    const double r0 = FlashRings[ring][0] * s, r1 = FlashRings[ring][1] * s;
    QRadialGradient light(c, r1);
    light.setColorAt(r0 / r1, QColor::fromRgbF(0.55 * (1 - color.redF()), 0.55 * (1 - color.greenF()),
                                               0.55 * (1 - color.blueF())));
    light.setColorAt((r0 + (r1 - r0) * 0.35) / r1, Qt::black);
    light.setColorAt(1, Qt::black);
    p.setPen(Qt::NoPen);
    p.setBrush(light);
    p.drawPath(litBlockPath(c, s, ring, a0, a1));
}

// A bright rim on the inner edge, where the light hits; not on narrow blocks.
bool hasRim(double s, int ring, double a0, double a1) {
    return a1 - a0 > 14 * s / (FlashRings[ring][0] * s);
}

void paintRim(QPainter& p, QPointF c, double s, int ring, double a0, double a1, double env) {
    if (!hasRim(s, ring, a0, a1)) return;
    const double r0 = FlashRings[ring][0] * s;
    QPainterPath rim;
    rim.moveTo(polar(c, r0 + 1.2 * s, a0 + 6 * s / r0));
    arcTo(rim, c, r0 + 1.2 * s, a0 + 6 * s / r0, a1 - 6 * s / r0);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(withAlpha(White, 0.55 * env), 1.4 * s, Qt::SolidLine, Qt::RoundCap));
    p.drawPath(rim);
}

void paintLitBlock(QPainter& p, QPointF c, double s, int ring, double a0, double a1,
                   const QColor& color, double env) {
    paintBlockGlow(p, c, s, ring, a0, a1, color, env);
    paintBlockFill(p, c, s, ring, a0, a1, color, env, env);
    paintRim(p, c, s, ring, a0, a1, env);
}

// The ray's block, from just past its ends: rays leave a little gap between blocks.
void flashAngles(double start, double sweep, double& a0, double& a1) {
    constexpr double pad = 0.004;
    a0 = start + pad;
    a1 = start + sweep - pad;
}

void paintTicks(QPainter& p, QPointF c, double s, double progress) {
    const QColor dim(0x22, 0x2A, 0x38), dimMajor(0x3A, 0x44, 0x58);
    for (int i = 0; i < 120; ++i) {
        const double a = i / 120.0 * 2 * Pi;
        const bool major = i % 10 == 0;
        const bool lit = progress >= 0 && i / 120.0 < progress;
        p.setPen(QPen(lit ? Theme::Accent : (major ? dimMajor : dim), 1.5 * std::max(0.8, s)));
        p.drawLine(polar(c, 287 * s, a), polar(c, (major ? 298 : 293) * s, a));
    }
}

// The whole device pixels round `logical` (the dial's coordinates, `grid`
// being where the dial falls between device pixels), filled with `fill`, and
// with `paint` drawn into them in the dial's coordinates. `at`: its place.
template <class Paint>
QImage paintedImage(const QRectF& logical, qreal dpr, QPointF grid, QPoint& at, const QColor& fill, Paint paint) {
    const QRect device = QRectF(logical.topLeft() * dpr + grid, logical.size() * dpr)
                             .toAlignedRect().adjusted(-2, -2, 2, 2);
    QImage image(device.size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(fill);
    QPainter q(&image);
    q.setRenderHint(QPainter::Antialiasing);
    q.translate(grid - QPointF(device.topLeft()));
    q.scale(dpr, dpr);
    paint(q);
    at = device.topLeft();
    return image;
}

// Building ray images gets this long per frame; rays still waiting are drawn afresh.
constexpr qint64 SpriteBudgetNs = 1'000'000;

} // namespace

// --- ScanDial ---

ScanDial::ScanDial(QWidget* parent) : QWidget(parent) {
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    // paintEvent covers every pixel (with the page colour), so nothing needs
    // drawing underneath first.
    setAttribute(Qt::WA_OpaquePaintEvent);
    // Frames 16 ms apart, steady enough for rays on the beat (see FrameTimer).
    connect(&m_anim, &FrameTimer::timeout, this, &ScanDial::tick);
}

void ScanDial::tick() {
    spawnFlashes(animationSeconds());
    const double s = std::min(width(), height()) / 600.0;
    const QPointF c(width() / 2.0, height() / 2.0);
    if (size() != m_areaSize) {
        m_areaSize = size();
        for (Flash& f : m_flashes) f.area = {};
        update();
    } else {
        // Only what moves: the ball's mirrors, the rays to draw now (and
        // those scheduled just ahead), and the rays drawn last frame; the
        // rest of the dial, and whatever lies over it, stays as it is. One
        // rectangle round them all: a region of several makes every drawing
        // call clip against it, which costs more than it saves.
        const double r = 101 * s + std::max(0.7, s);
        QRect dirty = m_painted;
        dirty |= QRectF(c.x() - r, c.y() - r, 2 * r, 2 * r).toAlignedRect().adjusted(-2, -2, 2, 2);
        for (Flash& f : m_flashes) dirty |= flashArea(f, c, s);
        update(dirty);
    }
    emit frame();
}

QRect ScanDial::flashArea(Flash& f, QPointF c, double s) const {
    if (f.area.isNull()) {
        double a0, a1;
        flashAngles(f.start, f.sweep, a0, a1);
        f.area = (beamPath(c, s, a0, a1, FlashRings[f.ring][0] * s).boundingRect()
                  | litBlockPath(c, s, f.ring, a0, a1, 5).boundingRect())
                     .toAlignedRect().adjusted(-2, -2, 2, 2);
    }
    return f.area;
}

void ScanDial::setProgress(double fraction) {
    if (m_progress == fraction) return;
    m_progress = fraction;
    m_backdrop = QImage();   // the ticks change
    update();
}

void ScanDial::setAnimating(bool on) {
    if (on && !m_anim.isActive()) {
        m_clock.start();
        m_anim.start();
    } else if (!on && m_anim.isActive()) {
        m_elapsed += m_clock.elapsed();
        m_anim.stop();
        // Hidden: let the images go; the next paint makes them again.
        m_cacheSize = {};
        m_backdrop = m_ballBase = m_ballRim = QImage();
        m_mirrors.clear();
        for (Flash& f : m_flashes) f.sprite = {};
    }
}

double ScanDial::animationSeconds() const {
    return (m_elapsed + (m_anim.isActive() ? m_clock.elapsed() : 0)) / 1000.0;
}

void ScanDial::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const double s = std::min(width(), height()) / 600.0;
    const QPointF c(width() / 2.0, height() / 2.0);
    checkCaches(p);
    const qreal dpr = m_cacheDpr;

    // The page colour and the ticks.
    if (m_backdrop.isNull()) {
        QPoint at;
        const QColor page = palette().color(QPalette::Window);
        m_backdrop = paintedImage(QRectF(rect()), dpr, m_gridOffset, at, page,
                                  [&](QPainter& q) { paintTicks(q, c, s, m_progress); });
        m_backdropAt = at;
    }
    p.setCompositionMode(QPainter::CompositionMode_Source);
    blit(p, m_backdropAt, m_backdrop);
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);

    const double now = animationSeconds();
    if (m_anim.isActive()) {
        // TEMPORARY: frame timing for the ray tuner.
        RayTuning& tuning = RayTuning::instance();
        const double gap = (now - m_lastFrame) * 1000;
        if (gap > 0 && gap < 1000) {
            m_gapSum += gap;
            ++m_gapCount;
            m_gapWorst = std::max(m_gapWorst, gap);
            if (m_gapSum >= 1000) {
                tuning.frameGapMs = m_gapSum / m_gapCount;
                tuning.worstGapMs = m_gapWorst;
                m_gapSum = m_gapWorst = 0;
                m_gapCount = 0;
            }
        }
        m_lastFrame = now;
    }
    paintFlashes(p, c, s, now);

    // The ball: its glow, body and rim kept as images, the mirrors coloured afresh.
    if (m_ballBase.isNull()) {
        m_ballBase = paintedImage(QRectF(c.x() - 114 * s, c.y() - 114 * s, 228 * s, 228 * s), dpr, m_gridOffset,
                                  m_ballBaseAt, Qt::transparent, [&](QPainter& q) { paintDiscoBallBase(q, c, s); });
        const double r = 101 * s + std::max(0.7, s);
        m_ballRim = paintedImage(QRectF(c.x() - r, c.y() - r, 2 * r, 2 * r), dpr, m_gridOffset, m_ballRimAt,
                                 Qt::transparent, [&](QPainter& q) { paintDiscoBallRim(q, c, s); });
    }
    blit(p, m_ballBaseAt, m_ballBase);
    m_mirrors.paint(p, c, s, now, dpr, m_gridOffset);
    blit(p, m_ballRimAt, m_ballRim);
}

void ScanDial::checkCaches(QPainter& p) {
    // The painter's own scale: usually devicePixelRatioF(), but not always
    // when drawn elsewhere with render().
    const QTransform device = p.deviceTransform();
    const qreal dpr = device.m11();
    const QPointF grid(device.dx() - std::floor(device.dx()), device.dy() - std::floor(device.dy()));
    const bool sameGrid = std::abs(grid.x() - m_gridOffset.x()) < 1e-6 && std::abs(grid.y() - m_gridOffset.y()) < 1e-6;
    if (size() == m_cacheSize && dpr == m_cacheDpr && sameGrid) return;
    m_cacheSize = size();
    m_cacheDpr = dpr;
    m_gridOffset = grid;
    m_backdrop = m_ballBase = m_ballRim = QImage();
    for (Flash& f : m_flashes) f.sprite = {};
}

void ScanDial::blit(QPainter& p, QPoint at, const QImage& image) const {
    // In device pixels, the image lands on whole pixels and is copied, not resampled.
    const QTransform logical = p.worldTransform();
    p.setWorldTransform(QTransform::fromScale(1 / m_cacheDpr, 1 / m_cacheDpr));
    p.drawImage(QPointF(at) - m_gridOffset, image);
    p.setWorldTransform(logical);
}

void ScanDial::spawnFlashes(double now) {
    m_flashes.erase(std::remove_if(m_flashes.begin(), m_flashes.end(),
                                   [now](const Flash& f) { return now > f.born + f.life; }),
                    m_flashes.end());
    double beats = 0;
    if (m_music && m_music->beatPosition(beats)) {
        spawnToMusic(now, beats);
    } else if (!m_music || !m_music->available()) {
        spawnAtRandom(now);
    }
    // With music that is paused, the rays rest.
}

// Without music: a steady, random sparkle.
void ScanDial::spawnAtRandom(double now) {
    // After a pause, start fresh rather than firing everything that was missed.
    if (m_nextFlash < now - 0.5) m_nextFlash = now;
    auto* rng = QRandomGenerator::global();
    while (m_nextFlash <= now) {
        const double born = m_nextFlash;
        m_nextFlash += 0.05 + rng->generateDouble() * 0.09;
        if (m_flashes.size() >= 14) continue;
        // Rings 2 to 4, the innermost left dark; the inner ones get more
        // blocks, as in a real chart.
        const int ring = 1 + std::min(2, int(rng->generateDouble() * rng->generateDouble() * 3.45));
        // One block per line out from the ball until it is gone: no ray
        // carrying on to the block behind, and none crossing another's path.
        addFlash(ring, born, 0.45 + rng->generateDouble() * 0.35, 1.0, 0, -1, 0.12, true);
    }
}

// With music: rays fire on the keys of the scan music's timeline (RayKeys,
// made from the music's parts); playKey() gives each part its look.
// RayTuning (temporary) holds a few settings of it.
void ScanDial::spawnToMusic(double now, double beats) {
    RayTuning& tuning = RayTuning::instance();
    const QVector<RayKey>& keys = RayKeys::instance().keys;
    if (keys.isEmpty()) {
        spawnAtRandom(now);
        return;
    }
    m_nextFlash = now;
    // Rays are scheduled this far ahead, so a key between two frames still
    // starts on time, and a ray set to peak early can.
    const double lead = tuning.leadMs / 1000.0;
    const double lookahead = 0.05 + std::max(0.0, lead);
    const double position = ScanMusic::FirstBeat + beats * ScanMusic::BeatSeconds;   // seconds
    const double ahead = position + lookahead;

    auto firstAfter = [&keys](double t) {
        return int(std::upper_bound(keys.begin(), keys.end(), t,
                                    [](double v, const RayKey& k) { return v < k.time; }) - keys.begin());
    };
    if (position < m_scheduledUntil - lookahead - 0.1 || position > m_scheduledUntil + 0.5) {
        // A jump (a new scan, a seek, the track looping): pick up from here.
        m_nextKey = firstAfter(position - 0.001);
    }
    m_scheduledUntil = ahead;

    for (; m_nextKey < keys.size() && keys[m_nextKey].time <= ahead; ++m_nextKey) {
        const RayKey& k = keys[m_nextKey];
        // A lane switched off in the tuner.
        if (tuning.off[k.lane]) continue;
        tuning.live[k.lane] = std::max(tuning.live[k.lane], k.strength);
        playKey(k, now + (k.time - position) - lead);
    }
}

namespace {

// Where a note's ray lands: two octaves around the dial, so a melody moving
// up a semitone moves its ray a step (15°) clockwise. -1 without a pitch.
double pitchAngle(int pitch) {
    return pitch < 0 ? -1 : (pitch % 24) / 24.0 * 2 * Pi;
}

} // namespace

// One key's rays, peaking at `at` (animation seconds).
//   Beat     the 126 BPM pulse: long rays out to the two outer rings (each
//            ray picks one) at random spots, but spread round the dial; one
//            more on a bar's first beat.
//   Piano    one ray where its pitch points, on the middle rings.
//   Strings  the same, outer, swelling in more slowly and lasting longer.
//   Voice    a crown of rays round both outer rings at once, on the first
//            note of each sung line.
//   Guitar   a ray where its pitch points and its mirror opposite, quick and
//            bright, lower notes inner: the dial dances to the solo.
void ScanDial::playKey(const RayKey& k, double at) {
    const RayTuning& tuning = RayTuning::instance();
    const double s = k.strength;
    // `count` rays evenly round `ring` from `angle` (or one at a free spot if
    // there is no angle), lighting up over `attack` seconds.
    auto burst = [&](int ring, int count, double angle, double life, double gain, double carryOn,
                     double attack) {
        life *= tuning.life;
        attack = std::min(attack, life * 0.5);
        if (angle < 0 && count > 1) angle = QRandomGenerator::global()->generateDouble() * 2 * Pi;
        for (int i = 0; i < count; ++i)
            addFlash(ring, at - attack, life, gain, carryOn,
                     angle < 0 ? -1 : angle + i * 2 * Pi / count, attack / life);
    };
    const double held = std::clamp(double(k.length), 0.0, 1.0);

    switch (k.lane) {
    case RayKeys::Beat: {
        auto* rng = QRandomGenerator::global();
        const int count = s >= 0.95 ? 4 : 3;
        const double life = 0.4 * tuning.life, attack = 0.03;
        // Each ray anywhere in its own share of the dial, so they never bunch
        // up; the shares start somewhere new each beat.
        const double base = rng->generateDouble() * 2 * Pi;
        for (int i = 0; i < count; ++i) {
            const double angle = base + (i + 0.1 + 0.8 * rng->generateDouble()) * 2 * Pi / count;
            addFlash(2 + int(rng->bounded(2)), at - attack, life, 0.5 + 0.5 * s, 0, angle, attack / life);
        }
        break;
    }
    case RayKeys::Piano:
        burst(k.pitch >= 72 ? 2 : 1, 1, pitchAngle(k.pitch), 0.3 + std::min(held, 0.4),
              0.45 + 0.55 * s, 0.35, 0.02);
        break;
    case RayKeys::Strings:
        burst(k.pitch >= 72 ? 3 : 2, 1, pitchAngle(k.pitch), 0.45 + std::min(held, 0.6),
              0.35 + 0.6 * s, 0.25, 0.1);
        break;
    case RayKeys::Voice: {
        const int count = std::max(3, int(std::lround(tuning.voiceRays * (0.5 + 0.5 * s))));
        const double angle = k.pitch >= 0 ? pitchAngle(k.pitch)
                                          : QRandomGenerator::global()->generateDouble() * 2 * Pi;
        const double life = 0.35 + std::min(held, 0.45);
        burst(3, count, angle, life, 0.5 + 0.5 * s, 0, 0.03);
        burst(2, std::max(2, count / 2), angle + Pi / count, life * 0.85, 0.4 + 0.5 * s, 0, 0.03);
        break;
    }
    case RayKeys::Guitar: {
        const int ring = k.pitch < 0 ? 2 : k.pitch < 52 ? 1 : k.pitch < 67 ? 2 : 3;
        burst(ring, 2, pitchAngle(k.pitch), 0.3 + std::min(held, 0.3), 0.6 + 0.4 * s, 0.5 * s, 0.015);
        break;
    }
    default:
        break;
    }
}

// A ray onto `ring` at `angle` (relighting any ray already there), or at a
// free random spot; sometimes it carries on and lights the block behind it too.
bool ScanDial::addFlash(int ring, double born, double life, double gain, double carryOn,
                        double angle, double rise, bool clearPath) {
    static const ColorKey keys[] = {
        ColorKey::Folder, ColorKey::Folder, ColorKey::Video, ColorKey::Image, ColorKey::Audio,
        ColorKey::Archive, ColorKey::Document, ColorKey::Code, ColorKey::Executable, ColorKey::Database,
    };
    auto* rng = QRandomGenerator::global();
    // Whether `f` is in the way of a ray onto `ring` at a0..a0+sweep born at
    // `from`: lighting that spot of the ring, mostly faded rays aside; or with a
    // clear path, showing at all anywhere along the way, as every beam starts
    // at the ball.
    auto overlapping = [clearPath](const Flash& f, int ring, double a0, double sweep, double from) {
        if (clearPath ? f.born + f.life < from : f.ring != ring || f.born + f.life * 0.6 < from)
            return false;
        const double d = std::remainder(a0 + sweep / 2 - (f.start + f.sweep / 2), 2 * Pi);
        return std::abs(d) < (sweep + f.sweep) / 2 + 0.04;
    };
    auto overlaps = [&](int ring, double a0, double sweep, double from) {
        return std::any_of(m_flashes.begin(), m_flashes.end(),
                           [&](const Flash& f) { return overlapping(f, ring, a0, sweep, from); });
    };

    // Inner rings get wider blocks, as in a real chart.
    const double maxSweep = (0.75 - ring * 0.13), minSweep = 0.12;
    const double sweep = minSweep + std::pow(rng->generateDouble(), 1.6) * (maxSweep - minSweep);
    double a0 = angle >= 0 ? std::fmod(angle - sweep / 2 + 4 * Pi, 2 * Pi)
                           : rng->generateDouble() * 2 * Pi;
    if (angle >= 0) {
        // A placed ray: it takes the spot from whatever lit it before.
        m_flashes.erase(std::remove_if(m_flashes.begin(), m_flashes.end(),
                                       [&](const Flash& f) {
                                           return f.born < born && overlapping(f, ring, a0, sweep, born);
                                       }),
                        m_flashes.end());
    } else {
        for (int tries = 0; tries < 4 && overlaps(ring, a0, sweep, born); ++tries)
            a0 = rng->generateDouble() * 2 * Pi;
    }
    if (m_flashes.size() >= 48 || overlaps(ring, a0, sweep, born)) return false;

    const QColor color = keyColor(keys[rng->bounded(int(std::size(keys)))]);
    // The block behind, if the ray carries on: checked before the ray itself
    // is added, which is in its way but belongs to it.
    bool carries = false;
    Flash behind{};
    if (ring < 3 && rng->generateDouble() < carryOn) {
        const double inner = sweep * (0.45 + rng->generateDouble() * 0.4);
        const double outerA0 = a0 + rng->generateDouble() * (sweep - inner);
        behind = {ring + 1, outerA0, inner, color, born + 0.05, life * 0.85, gain * 0.9, rise};
        carries = !overlaps(ring + 1, outerA0, inner, born);
    }
    m_flashes.append({ring, a0, sweep, color, born, life, gain, rise});
    if (carries) m_flashes.append(behind);
    return true;
}

void ScanDial::paintFlashes(QPainter& p, QPointF c, double s, double now) {
    QElapsedTimer clock;
    clock.start();
    qint64 building = 0;
    const bool areasKnown = size() == m_areaSize;
    m_painted = QRect();
    p.save();
    for (Flash& f : m_flashes) {
        const double t = (now - f.born) / f.life;
        if (t < 0 || t > 1) continue;
        // Snaps on, then fades out softly.
        const double rise = f.rise;
        const double env = f.gain * (t < rise ? 1 - std::pow(1 - t / rise, 3)
                                              : std::pow(1 - (t - rise) / (1 - rise), 2));
        if (env <= 0.01) continue;
        if (areasKnown) m_painted |= flashArea(f, c, s);

        if (f.sprite.image.isNull() && building < SpriteBudgetNs) {
            const qint64 from = clock.nsecsElapsed();
            f.sprite = makeRaySprite(f, c, s);
            building += clock.nsecsElapsed() - from;
        }
        if (!f.sprite.image.isNull()) {
            drawRaySprite(p, f.sprite, env);
            continue;
        }
        double a0, a1;
        flashAngles(f.start, f.sweep, a0, a1);
        paintBeam(p, c, s, a0, a1, FlashRings[f.ring][0] * s, f.color, env);
        paintLitBlock(p, c, s, f.ring, a0, a1, f.color, env);
    }
    p.restore();

    // Rays about to show (scheduled ahead with the music), with the time left.
    clock.restart();
    for (Flash& f : m_flashes) {
        if (clock.nsecsElapsed() >= SpriteBudgetNs) break;
        if (f.born > now && f.sprite.image.isNull()) f.sprite = makeRaySprite(f, c, s);
    }
}

ScanDial::RaySprite ScanDial::makeRaySprite(const Flash& f, QPointF c, double s) const {
    double a0, a1;
    flashAngles(f.start, f.sweep, a0, a1);
    const double r0 = FlashRings[f.ring][0] * s;
    const qreal dpr = m_cacheDpr;
    auto toDevice = [&](const QRectF& r) {
        return QRectF(r.topLeft() * dpr + m_gridOffset, r.size() * dpr).toAlignedRect().adjusted(-2, -2, 2, 2);
    };
    const QRect glow = toDevice(beamPath(c, s, a0, a1, r0).boundingRect()
                                | litBlockPath(c, s, f.ring, a0, a1, 5).boundingRect());
    const QRect block = toDevice(litBlockPath(c, s, f.ring, a0, a1).boundingRect());
    const bool rim = hasRim(s, f.ring, a0, a1);

    RaySprite r;
    r.image = QImage(std::max(glow.width(), block.width()), glow.height() + (rim ? 3 : 2) * block.height(),
                     QImage::Format_ARGB32_Premultiplied);
    r.image.fill(Qt::transparent);
    r.glow = QRect(QPoint(0, 0), glow.size());
    r.fill = QRect(QPoint(0, glow.height()), block.size());
    r.light = r.fill.translated(0, block.height());
    r.rim = rim ? r.light.translated(0, block.height()) : QRect();
    r.glowAt = glow.topLeft();
    r.blockAt = block.topLeft();

    QPainter q(&r.image);
    q.setRenderHint(QPainter::Antialiasing);
    // Draws in the dial's coordinates into the layer `layer`, which shows `device`.
    auto into = [&](const QRect& layer, const QRect& device) {
        q.resetTransform();
        q.translate(m_gridOffset + QPointF(layer.topLeft() - device.topLeft()));
        q.scale(dpr, dpr);
    };
    into(r.glow, glow);
    paintBeam(q, c, s, a0, a1, r0, f.color, 1);
    paintBlockGlow(q, c, s, f.ring, a0, a1, f.color, 1);
    into(r.fill, block);
    paintBlockFill(q, c, s, f.ring, a0, a1, f.color, 1, 0);
    into(r.light, block);
    paintBlockWhitening(q, c, s, f.ring, a0, a1, f.color);
    if (rim) {
        into(r.rim, block);
        paintRim(q, c, s, f.ring, a0, a1, 1);
    }
    return r;
}

// The layers at the ray's brightness. Fading the whole ray with opacity is
// what drawing it afresh does to every part but the whitening, which grows
// with the brightness as well: it is added, scaled by its square.
void ScanDial::drawRaySprite(QPainter& p, const RaySprite& r, double env) const {
    const QTransform logical = p.worldTransform();
    p.setWorldTransform(QTransform::fromScale(1 / m_cacheDpr, 1 / m_cacheDpr));
    const QPointF glowAt = QPointF(r.glowAt) - m_gridOffset, blockAt = QPointF(r.blockAt) - m_gridOffset;
    p.setOpacity(env);
    p.drawImage(glowAt, r.image, r.glow);
    p.drawImage(blockAt, r.image, r.fill);
    p.setCompositionMode(QPainter::CompositionMode_Plus);
    p.setOpacity(env * env);
    p.drawImage(blockAt, r.image, r.light);
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    if (!r.rim.isNull()) {
        p.setOpacity(env);
        p.drawImage(blockAt, r.image, r.rim);
    }
    p.setOpacity(1);
    p.setWorldTransform(logical);
}

// --- ProgressLine ---

ProgressLine::ProgressLine(QWidget* parent) : QWidget(parent) {
    setFixedHeight(2);
    m_clock.start();
}

void ProgressLine::setProgress(double fraction) {
    m_progress = fraction;
    update();
}

void ProgressLine::setAnimating(bool on) {
    m_animating = on;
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
    m_clock.start();
}

void PulseDot::setAnimating(bool on) {
    if (m_animating == on) return;
    m_animating = on;
    update();
}

void PulseDot::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const double t = std::fmod(m_clock.elapsed() / 1600.0, 1.0);
    const double opacity = 0.35 + 0.65 * (0.5 + 0.5 * std::cos(t * 2 * Pi));
    p.setOpacity(m_animating ? opacity : 1.0);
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

    // The readouts under the dial: status, path and stats.
    auto* body = new QVBoxLayout;
    body->setContentsMargins(24, 0, 24, 20);
    body->setSpacing(0);

    m_dial = new ScanDial;
    // The rays' timeline with music. Without music, or without the timeline,
    // the rays sparkle at random.
    RayKeys::instance().load(QStringLiteral(":/scan-keys.json"));
    m_scanStatus = new QLabel;
    m_scanStatus->setAlignment(Qt::AlignCenter);
    m_scanStatus->setTextFormat(Qt::RichText);
    m_scanStatus->setFont(Theme::font(13));
    m_scanStatus->setStyleSheet(QStringLiteral("color: #9AA4B5;"));
    body->addWidget(m_scanStatus);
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

    // The dial takes the place the results chart will (placeDial()), and the
    // readouts sit over its foot, the animation playing on behind them.
    auto* stage = new QGridLayout;
    stage->setContentsMargins(0, 0, 0, 0);
    m_dialBox = new QVBoxLayout;
    m_dialBox->addWidget(m_dial);
    stage->addLayout(m_dialBox, 0, 0);
    auto* readouts = new QWidget;
    readouts->setLayout(body);
    stage->addWidget(readouts, 0, 0, Qt::AlignBottom);
    root->addLayout(stage, 1);
    readouts->raise();

    // One timer for everything that moves (the dial's), so each frame is one repaint.
    connect(m_dial, &ScanDial::frame, this, [this]() {
        if (m_line->animating()) m_line->update();
        if (m_pulse->animating()) m_pulse->update();
    });

    m_tick.setInterval(1000);
    connect(&m_tick, &QTimer::timeout, this, &ScanPage::updateFromState);
    connect(m_state, &AppState::scanStateChanged, this, &ScanPage::syncMusic);
    connect(m_state, &AppState::stateChanged, this, &ScanPage::syncMusic);   // the setting

    // TEMPORARY: the ray tuner (see ray_tuner.h).
    auto* tune = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+T")), this);
    connect(tune, &QShortcut::activated, this, [this]() {
        static QPointer<RayTuner> tuner;
        if (!tuner) tuner = new RayTuner(window());
        tuner->show();
        tuner->raise();
    });

    syncMusic();
    updateFromState();
}

ScanPage::~ScanPage() = default;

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
    if (on && (state == ScanState::Scanning || state == ScanState::Building)) m_music.start();
    else m_music.stop();   // fades out; nothing if it isn't playing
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
                                  ChartFrame::LegendGap + legend + ChartFrame::Bottom + ChartFrame::StatusBar);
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

    const QString label = s.t(building ? "progress.building_chart" : "progress.scanning_items");
    const QString amount = building ? QStringLiteral("100%")
                           : fraction >= 0 ? QString::number(static_cast<int>(fraction * 100)) + u'%'
                                           : compactCount(pr.itemsProcessed);
    m_scanStatus->setText(QStringLiteral("%1 &nbsp; <span style=\"color:#F1F4F9; font-weight:700;\">%2</span> &nbsp;·&nbsp; %3")
                              .arg(label.toHtmlEscaped(), amount.toHtmlEscaped(), sub.toHtmlEscaped()));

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
