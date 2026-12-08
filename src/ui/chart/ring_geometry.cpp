#include "ui/chart/ring_geometry.h"
#include <QPainterPath>
#include <QPointF>
#include <QRectF>
#include <algorithm>
#include <cmath>

namespace RingGeometry {

QPointF polar(QPointF c, double r, double a) {
    const double t = a - Pi / 2.0;
    return {c.x() + r * std::cos(t), c.y() + r * std::sin(t)};
}

void arcTo(QPainterPath& path, QPointF c, double r, double from, double to) {
    const QRectF rect(c.x() - r, c.y() - r, 2 * r, 2 * r);
    path.arcTo(rect, -(from - Pi / 2.0) * 180.0 / Pi, -(to - from) * 180.0 / Pi);
}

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

} // namespace RingGeometry
