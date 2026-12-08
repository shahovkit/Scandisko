#include "ui/chart/scan_dial.h"
#include "platform/frame_timer.h"
#include "ui/chart/disco_ball.h"
#include "ui/chart/ray_painting.h"
#include "ui/chart/ray_scheduler.h"
#include "ui/chart/ring_geometry.h"
#include "ui/style/theme.h"
#include <QColor>
#include <QElapsedTimer>
#include <QImage>
#include <QPainter>
#include <QPalette>
#include <QPen>
#include <QRect>
#include <QRectF>
#include <QTransform>
#include <algorithm>
#include <cmath>

using RingGeometry::Pi;
using RingGeometry::polar;
using RingGeometry::Rings;
using namespace RayPainting;

namespace {

// The progress ticks round the outside: lit up to `progress` (< 0: none).
void paintTicks(QPainter& p, QPointF c, double s, double progress) {
    for (int i = 0; i < 120; ++i) {
        const double a = i / 120.0 * 2 * Pi;
        const bool major = i % 10 == 0;
        const bool lit = progress >= 0 && i / 120.0 < progress;
        p.setPen(QPen(lit ? Theme::Accent : (major ? Theme::TickMajor : Theme::TickMinor),
                      1.5 * std::max(0.8, s)));
        p.drawLine(polar(c, 287 * s, a), polar(c, (major ? 298 : 293) * s, a));
    }
}

// The whole device pixels round `logical` (the dial's coordinates, `grid`
// being where the dial falls between device pixels), filled with `fill`, and
// with `paint` drawn into them in the dial's coordinates. `at`: its place.
template <class Paint>
QImage paintedImage(const QRectF& logical, qreal dpr, QPointF grid, QPoint& at, const QColor& fill,
                    Paint paint) {
    const QRect device =
        QRectF(logical.topLeft() * dpr + grid, logical.size() * dpr).toAlignedRect().adjusted(-2, -2, 2, 2);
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

// A ray's brightness at `now`: snaps on, then fades out softly.
double envelope(const Flash& f, double now) {
    const double t = (now - f.born) / f.life;
    if (t < 0 || t > 1) return 0;
    const double rise = f.rise;
    return f.gain * (t < rise ? 1 - std::pow(1 - t / rise, 3) : std::pow(1 - (t - rise) / (1 - rise), 2));
}

} // namespace

ScanDial::ScanDial(QWidget* parent) : QWidget(parent) {
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    // paintEvent covers every pixel (with the page colour), so nothing needs
    // drawing underneath first.
    setAttribute(Qt::WA_OpaquePaintEvent);
    // Frames 16 ms apart, steady enough for rays on the beat (see FrameTimer).
    connect(&m_anim, &FrameTimer::timeout, this, &ScanDial::tick);
}

void ScanDial::tick() {
    m_rays.advance(animationSeconds());
    const double s = std::min(width(), height()) / 600.0;
    const QPointF c(width() / 2.0, height() / 2.0);
    if (size() != m_areaSize) {
        m_areaSize = size();
        for (Flash& f : m_rays.flashes()) f.area = {};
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
        for (Flash& f : m_rays.flashes()) dirty |= flashArea(f, c, s);
        update(dirty);
    }
    emit frame();
}

QRect ScanDial::flashArea(Flash& f, QPointF c, double s) const {
    if (f.area.isNull()) {
        double a0 = 0, a1 = 0;
        flashAngles(f.start, f.sweep, a0, a1);
        f.area = (beamPath(c, s, a0, a1, Rings[f.ring][0] * s).boundingRect()
                  | litBlockPath(c, s, f.ring, a0, a1, 5).boundingRect())
                     .toAlignedRect()
                     .adjusted(-2, -2, 2, 2);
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
        for (Flash& f : m_rays.flashes()) f.sprite = {};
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
    paintBackdrop(p, c, s);
    const double now = animationSeconds();
    paintFlashes(p, c, s, now);
    paintBall(p, c, s, now);
}

void ScanDial::paintBackdrop(QPainter& p, QPointF c, double s) {
    if (m_backdrop.isNull()) {
        QPoint at;
        const QColor page = palette().color(QPalette::Window);
        m_backdrop = paintedImage(QRectF(rect()), m_cacheDpr, m_gridOffset, at, page,
                                  [&](QPainter& q) { paintTicks(q, c, s, m_progress); });
        m_backdropAt = at;
    }
    p.setCompositionMode(QPainter::CompositionMode_Source);
    blit(p, m_backdropAt, m_backdrop);
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);
}

// Its glow, body and rim kept as images, the mirrors coloured afresh.
void ScanDial::paintBall(QPainter& p, QPointF c, double s, double now) {
    const qreal dpr = m_cacheDpr;
    if (m_ballBase.isNull()) {
        m_ballBase =
            paintedImage(QRectF(c.x() - 114 * s, c.y() - 114 * s, 228 * s, 228 * s), dpr, m_gridOffset,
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
    const bool sameGrid =
        std::abs(grid.x() - m_gridOffset.x()) < 1e-6 && std::abs(grid.y() - m_gridOffset.y()) < 1e-6;
    if (size() == m_cacheSize && dpr == m_cacheDpr && sameGrid) return;
    m_cacheSize = size();
    m_cacheDpr = dpr;
    m_gridOffset = grid;
    m_backdrop = m_ballBase = m_ballRim = QImage();
    for (Flash& f : m_rays.flashes()) f.sprite = {};
}

void ScanDial::blit(QPainter& p, QPoint at, const QImage& image) const {
    // In device pixels, the image lands on whole pixels and is copied, not resampled.
    const QTransform logical = p.worldTransform();
    p.setWorldTransform(QTransform::fromScale(1 / m_cacheDpr, 1 / m_cacheDpr));
    p.drawImage(QPointF(at) - m_gridOffset, image);
    p.setWorldTransform(logical);
}

void ScanDial::paintFlashes(QPainter& p, QPointF c, double s, double now) {
    QElapsedTimer clock;
    clock.start();
    qint64 building = 0;
    const bool areasKnown = size() == m_areaSize;
    m_painted = QRect();
    p.save();
    for (Flash& f : m_rays.flashes()) {
        const double env = envelope(f, now);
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
        double a0 = 0, a1 = 0;
        flashAngles(f.start, f.sweep, a0, a1);
        paintBeam(p, c, s, a0, a1, Rings[f.ring][0] * s, f.color, env);
        paintLitBlock(p, c, s, f.ring, a0, a1, f.color, env);
    }
    p.restore();

    // Rays about to show (scheduled ahead with the music), with the time left.
    clock.restart();
    for (Flash& f : m_rays.flashes()) {
        if (clock.nsecsElapsed() >= SpriteBudgetNs) break;
        if (f.born > now && f.sprite.image.isNull()) f.sprite = makeRaySprite(f, c, s);
    }
}

RaySprite ScanDial::makeRaySprite(const Flash& f, QPointF c, double s) const {
    double a0 = 0, a1 = 0;
    flashAngles(f.start, f.sweep, a0, a1);
    const double r0 = Rings[f.ring][0] * s;
    const qreal dpr = m_cacheDpr;
    auto toDevice = [&](const QRectF& r) {
        return QRectF(r.topLeft() * dpr + m_gridOffset, r.size() * dpr)
            .toAlignedRect()
            .adjusted(-2, -2, 2, 2);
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
