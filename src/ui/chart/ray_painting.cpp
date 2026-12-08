#include "ui/chart/ray_painting.h"
#include "ui/chart/ring_geometry.h"
#include "ui/style/theme.h"
#include <QColor>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPointF>
#include <QRadialGradient>
#include <algorithm>
#include <utility>

using RingGeometry::arcTo;
using RingGeometry::polar;
using RingGeometry::Rings;

namespace {

QColor withAlpha(QColor c, double a) {
    c.setAlphaF(static_cast<float>(std::clamp(a, 0.0, 1.0)));
    return c;
}

} // namespace

namespace RayPainting {

void flashAngles(double start, double sweep, double& a0, double& a1) {
    constexpr double pad = 0.004;
    a0 = start + pad;
    a1 = start + sweep - pad;
}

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

void paintBeam(QPainter& p, QPointF c, double s, double a0, double a1, double r0, const QColor& color,
               double env) {
    const double rb = 96 * s;
    QRadialGradient ray(c, r0);
    ray.setColorAt(rb / r0, withAlpha(Theme::blend(color, QColor(Qt::white), 0.5), 0));
    ray.setColorAt(1, withAlpha(Theme::blend(color, QColor(Qt::white), 0.3), 0.22 * env));
    p.setPen(Qt::NoPen);
    p.setBrush(ray);
    p.drawPath(beamPath(c, s, a0, a1, r0));
}

QPainterPath litBlockPath(QPointF c, double s, int ring, double a0, double a1, double grow) {
    const double r0 = Rings[ring][0] * s, r1 = Rings[ring][1] * s, g = grow * s;
    return RingGeometry::ringBlock(c, r0 - g, r1 + g, a0 - g / r0, a1 + g / r0, 6 * s + g);
}

// Filled rather than stroked with a wide pen, which costs far more to draw.
void paintBlockGlow(QPainter& p, QPointF c, double s, int ring, double a0, double a1, const QColor& color,
                    double env) {
    p.setPen(Qt::NoPen);
    for (const auto& [grow, alpha] : {std::pair{5.0, 0.10}, std::pair{2.0, 0.22}}) {
        p.setBrush(withAlpha(color, alpha * env));
        p.drawPath(litBlockPath(c, s, ring, a0, a1, grow));
    }
}

void paintBlockFill(QPainter& p, QPointF c, double s, int ring, double a0, double a1, const QColor& color,
                    double env, double whiten) {
    const double r0 = Rings[ring][0] * s, r1 = Rings[ring][1] * s;
    QRadialGradient fill(c, r1);
    fill.setColorAt(r0 / r1, withAlpha(Theme::blend(color, QColor(Qt::white), 0.55 * whiten), env));
    fill.setColorAt((r0 + (r1 - r0) * 0.35) / r1, withAlpha(color, env));
    fill.setColorAt(1, withAlpha(Theme::blend(color, Theme::RayShade, 0.55), 0.9 * env));
    p.setPen(Qt::NoPen);
    p.setBrush(fill);
    p.drawPath(litBlockPath(c, s, ring, a0, a1));
}

// Opaque, so its colour is the amount to add.
void paintBlockWhitening(QPainter& p, QPointF c, double s, int ring, double a0, double a1,
                         const QColor& color) {
    const double r0 = Rings[ring][0] * s, r1 = Rings[ring][1] * s;
    QRadialGradient light(c, r1);
    light.setColorAt(r0 / r1,
                     QColor::fromRgbF(0.55f * (1 - color.redF()), 0.55f * (1 - color.greenF()),
                                      0.55f * (1 - color.blueF())));
    light.setColorAt((r0 + (r1 - r0) * 0.35) / r1, Qt::black);
    light.setColorAt(1, Qt::black);
    p.setPen(Qt::NoPen);
    p.setBrush(light);
    p.drawPath(litBlockPath(c, s, ring, a0, a1));
}

bool hasRim(double s, int ring, double a0, double a1) {
    return a1 - a0 > 14 * s / (Rings[ring][0] * s);
}

void paintRim(QPainter& p, QPointF c, double s, int ring, double a0, double a1, double env) {
    if (!hasRim(s, ring, a0, a1)) return;
    const double r0 = Rings[ring][0] * s;
    QPainterPath rim;
    rim.moveTo(polar(c, r0 + 1.2 * s, a0 + 6 * s / r0));
    arcTo(rim, c, r0 + 1.2 * s, a0 + 6 * s / r0, a1 - 6 * s / r0);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(withAlpha(QColor(Qt::white), 0.55 * env), 1.4 * s, Qt::SolidLine, Qt::RoundCap));
    p.drawPath(rim);
}

void paintLitBlock(QPainter& p, QPointF c, double s, int ring, double a0, double a1, const QColor& color,
                   double env) {
    paintBlockGlow(p, c, s, ring, a0, a1, color, env);
    paintBlockFill(p, c, s, ring, a0, a1, color, env, env);
    paintRim(p, c, s, ring, a0, a1, env);
}

} // namespace RayPainting
