#pragma once

#include <QColor>
#include <QPainterPath>
#include <QPointF>

class QPainter;

// How the scan dial draws a ray: a faint beam from the ball out to a sunburst
// block on `ring` (0-3, RingGeometry::Rings), which lights up as if the ray hit
// it. `c` is the dial's center, `s` its scale, a0..a1 the block's angles and
// `env` (0..1) how far the ray is lit. In layers, so a ray can be drawn once
// and kept (ScanDial's ray sprites).
namespace RayPainting {

// The ray's block, from just past its ends: rays leave a little gap between blocks.
void flashAngles(double start, double sweep, double& a0, double& a1);

// A faint wedge of light from the ball out to radius `r0`.
QPainterPath beamPath(QPointF c, double s, double a0, double a1, double r0);
void paintBeam(QPainter& p, QPointF c, double s, double a0, double a1, double r0, const QColor& color,
               double env);

// The block's outline, `grow` view box units larger all round.
QPainterPath litBlockPath(QPointF c, double s, int ring, double a0, double a1, double grow = 0);

// Glow: two faint, slightly larger copies behind the block.
void paintBlockGlow(QPainter& p, QPointF c, double s, int ring, double a0, double a1, const QColor& color,
                    double env);
// The block itself: `env` sets how opaque it is, `whiten` how far its inner
// edge goes toward white (both `env` when drawn afresh).
void paintBlockFill(QPainter& p, QPointF c, double s, int ring, double a0, double a1, const QColor& color,
                    double env, double whiten);
// What whitening the inner edge adds to the block at full strength, as colour
// to add: scaled by env², it turns paintBlockFill(.., env, 0) into
// paintBlockFill(.., env, env).
void paintBlockWhitening(QPainter& p, QPointF c, double s, int ring, double a0, double a1,
                         const QColor& color);

// A bright rim on the inner edge, where the light hits; not on narrow blocks.
bool hasRim(double s, int ring, double a0, double a1);
void paintRim(QPainter& p, QPointF c, double s, int ring, double a0, double a1, double env);

// The whole block drawn afresh: glow, fill and rim.
void paintLitBlock(QPainter& p, QPointF c, double s, int ring, double a0, double a1, const QColor& color,
                   double env);

} // namespace RayPainting
