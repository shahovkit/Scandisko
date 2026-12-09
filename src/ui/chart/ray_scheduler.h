#pragma once

#include <QColor>
#include <QImage>
#include <QPoint>
#include <QRect>
#include <QVector>

// A ray drawn once at full strength into one image, its layers stacked:
// beam and glow, block, the block's whitening, rim. Drawn back with the
// ray's brightness as opacity (the whitening with its square, added), it
// looks the same as the ray drawn afresh, for a fraction of the cost.
struct RaySprite {
    QImage image;                   // device pixels
    QRect glow, fill, light, rim;   // its layers; rim empty if none
    QPoint glowAt, blockAt;         // where they go, device pixels from the dial's own
};

// A sunburst block that lights up briefly, as if a ray from the ball hit it.
struct Flash {
    int ring = 0;
    double start = 0, sweep = 0;   // radians, 0 = 12 o'clock, clockwise
    QColor color;
    double born = 0, life = 0;   // animation seconds
    double gain = 0;             // peak brightness, 0..1
    double rise = 0.12;          // share of the life spent lighting up
    // Kept by the dial that draws the ray:
    RaySprite sprite;   // made when there is time; drawn afresh until then
    QRect area;         // what it covers, beam to glow (dial pixels); empty until known
};

// When and where the scan dial's rays fire: a steady, random sparkle, each
// ray onto a free spot of a ring with a clear path from the ball.
class RayScheduler {
public:
    // Drops the rays that are over by `now` (animation seconds) and adds the
    // ones due.
    void advance(double now);

    QVector<Flash>& flashes() { return m_flashes; }

private:
    void addFlash(int ring, double born, double life);

    QVector<Flash> m_flashes;
    double m_nextFlash = 0;
};
