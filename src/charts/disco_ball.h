#pragma once

#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <cmath>

// Shared by the scan animation and its stationary echo in the result. In
// three parts, so the scan animation can keep the parts that don't move as
// images: paintDiscoBall() draws them all.

// The glow around the ball, and its body.
inline void paintDiscoBallBase(QPainter& p, QPointF c, double s) {
    QRadialGradient halo(c, 114 * s);
    halo.setColorAt(0.75, QColor(133, 159, 255, 45));
    halo.setColorAt(1, QColor(133, 159, 255, 0));
    p.setPen(Qt::NoPen);
    p.setBrush(halo);
    p.drawEllipse(c, 114 * s, 114 * s);
    p.setBrush(QColor(0x18, 0x21, 0x35));
    p.drawEllipse(c, 101 * s, 101 * s);
}

// The colour of the mirror in `row` and `col` at `seconds`, from the middle
// (`lat`, `lon`) of the part of it showing.
inline QRgb discoBallMirrorColour(int row, int col, double lat, double lon, double seconds) {
    const double x = std::cos(lat) * std::sin(lon), y = std::sin(lat);
    const double light = std::exp(-((x + .35) * (x + .35) + (y + .4) * (y + .4)) * 3.2);
    const double twinkle = std::pow(std::max(0.0, std::sin(seconds * 1.7 + col * 2.3 + row * 1.1)), 12);
    const int shade = std::clamp(int(65 + 100 * light + 30 * std::cos(lon) + 45 * twinkle), 0, 235);
    return qRgb(int(shade * 0.75), int(shade * 0.84), std::min(255, shade + 35));
}

// The mirrors, turning and twinkling.
inline void paintDiscoBallTiles(QPainter& p, QPointF c, double s, double seconds) {
    constexpr double Pi = 3.14159265358979323846;
    // Project a rotating grid of mirrors onto a sphere. Longitude moves while
    // the light stays in place, so individual tiles catch it as they pass.
    const double R = 101 * s;
    auto project = [c, R](double lat, double lon) {
        return QPointF(c.x() + R * std::cos(lat) * std::sin(lon),
                       c.y() + R * std::sin(lat));
    };
    p.setPen(Qt::NoPen);
    constexpr int rows = 12, columns = 24;
    const double phase = std::fmod(seconds * 0.38, 2 * Pi);
    for (int row = 0; row < rows; ++row) {
        const double lat0 = -Pi / 2 + row * Pi / rows + .009;
        const double lat1 = -Pi / 2 + (row + 1) * Pi / rows - .009;
        for (int col = 0; col < columns; ++col) {
            double lon0 = -Pi + col * 2 * Pi / columns + phase + .009;
            lon0 = std::remainder(lon0, 2 * Pi);
            double lon1 = lon0 + 2 * Pi / columns - .018;
            if (lon0 >= Pi / 2 || lon1 <= -Pi / 2) continue;
            lon0 = std::max(lon0, -Pi / 2);
            lon1 = std::min(lon1, Pi / 2);
            p.setBrush(QColor(discoBallMirrorColour(row, col, (lat0 + lat1) / 2, (lon0 + lon1) / 2, seconds)));
            QPainterPath tile;
            tile.moveTo(project(lat0, lon0));
            for (int k = 1; k <= 4; ++k) tile.lineTo(project(lat0, lon0 + (lon1 - lon0) * k / 4));
            for (int k = 1; k <= 4; ++k) tile.lineTo(project(lat0 + (lat1 - lat0) * k / 4, lon1));
            for (int k = 1; k <= 4; ++k) tile.lineTo(project(lat1, lon1 - (lon1 - lon0) * k / 4));
            for (int k = 1; k <= 4; ++k) tile.lineTo(project(lat1 - (lat1 - lat0) * k / 4, lon0));
            tile.closeSubpath();
            p.drawPath(tile);
        }
    }
}

// The thin rim round the ball, drawn over the mirrors.
inline void paintDiscoBallRim(QPainter& p, QPointF c, double s) {
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(190, 207, 255, 105), std::max(0.7, s)));
    p.drawEllipse(c, 101 * s, 101 * s);
}

inline void paintDiscoBall(QPainter& p, QPointF c, double s, double seconds) {
    paintDiscoBallBase(p, c, s);
    paintDiscoBallTiles(p, c, s, seconds);
    paintDiscoBallRim(p, c, s);
}
