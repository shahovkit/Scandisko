#pragma once

#include <QImage>
#include <QPainter>
#include <vector>

// The disco ball's mirrors for the scan animation, as paintDiscoBallTiles()
// draws them, but worked out pixel by pixel instead of filled as shapes: where
// each pixel of the ball lands on the sphere is found once, so a frame only
// looks up each pixel's mirror and colours it, 4 pixels at a time: two to
// three times faster. Where there is no SSE2 (ARM), it draws the shapes.
class DiscoBallMirrors {
public:
    // Draws the mirrors at `seconds` over the ball's body. `dpr` is the
    // painter's scale and `grid` where its origin falls between device pixels.
    void paint(QPainter& p, QPointF c, double s, double seconds, qreal dpr, QPointF grid);
    // Lets the images go; the next paint makes them again.
    void clear();

private:
    void build();

    QPointF m_c, m_grid;
    double m_s = 0;
    qreal m_dpr = 0;
    QImage m_image;   // the ball's device pixels
    QPoint m_at;      // its corner, in device pixels

    // One entry per pixel on the ball, in groups of 4 (padded with a pixel off it).
    std::vector<int> m_index;        // in the image
    std::vector<float> m_lon;        // longitude on the sphere, radians, -pi/2..pi/2
    std::vector<float> m_pxPerLon;   // pixels per radian of longitude here
    std::vector<float> m_latEdge;    // pixels to the nearest edge of its row of mirrors (< 0: in the gap)
    std::vector<float> m_cover;      // how much of the pixel is on the ball
    std::vector<float> m_rowBase;    // its row of mirrors x 24
};
