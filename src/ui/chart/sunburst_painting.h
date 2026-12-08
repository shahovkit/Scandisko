#pragma once

#include "ui/chart/sunburst_layout.h"
#include <QImage>
#include <QPoint>
#include <QPointF>

class QPainter;

// How the sunburst draws its parts. `c` is the chart's center and `s` its
// scale (view box units to pixels).
namespace SunburstPainting {

// A block on the rings; `lit` when hovered: brighter, with a soft glow.
void paintSegment(QPainter& p, const ArcSegment& seg, QPointF c, double s, bool lit);

// A block's name, drawn once into an image (device pixels) to be blitted.
struct Label {
    QImage image;
    QPoint at;   // where it goes, device pixels
};
// Null if the block has no name or it doesn't fit.
Label makeLabel(const ArcSegment& seg, QPointF c, double s, qreal dpr);

// The ticks round the outer ring.
void paintTicks(QPainter& p, QPointF c, double s);

// The center disc's backdrop, with the faint disco ball at `discoTime`.
void paintCenterDisc(QPainter& p, QPointF c, double s, double discoTime);

// Draws a cached image 1:1 onto the device pixels.
void blit(QPainter& p, QPoint at, const QImage& image, qreal dpr);

} // namespace SunburstPainting
