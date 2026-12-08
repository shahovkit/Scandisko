#pragma once

#include <QPainterPath>
#include <QPointF>

// The chart's rings, shared by the results chart and the scan dial (whose rays
// land where the chart's blocks will be). Sizes are in the design's 600x600
// view box; angles in radians, 0 = 12 o'clock, clockwise.
namespace RingGeometry {

constexpr double Pi = 3.14159265358979323846;
constexpr double ViewBox = 600.0;
constexpr double CenterRadius = 102.0;   // the center disc
constexpr int RingCount = 4;
constexpr double Rings[RingCount][2] = {{110, 160}, {164, 208}, {212, 246}, {250, 280}};   // inner, outer
constexpr double CornerRadius = 6.0;

// The point at radius `r` and angle `a` round `c` (screen y grows downward).
QPointF polar(QPointF c, double r, double a);

// Continues `path` along the circle of radius `r` round `c`, from angle `from` to `to`.
void arcTo(QPainterPath& path, QPointF c, double r, double from, double to);

// A ring block from radius r0 to r1 and angle a0 to a1, its corners rounded by
// `corner` (less if the block is too small for it).
QPainterPath ringBlock(QPointF c, double r0, double r1, double a0, double a1, double corner);

} // namespace RingGeometry
