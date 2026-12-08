#pragma once

#include <QColor>
#include <QImage>
#include <QPoint>
#include <QRect>
#include <QVector>

class ScanMusic;
struct RayKey;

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

// When and where the scan dial's rays fire: in time with the scan music, on
// the keys of its timeline (RayKeys), each part of the music with its own
// look; at random when there is no music. Rays are scheduled a little ahead,
// so they can be drawn before they show.
class RayScheduler {
public:
    // The music to follow; null for none.
    void setMusic(const ScanMusic* music) { m_music = music; }

    // Drops the rays that are over by `now` (animation seconds) and adds the
    // ones due.
    void advance(double now);

    QVector<Flash>& flashes() { return m_flashes; }

private:
    void spawnAtRandom(double now);
    void spawnToMusic(double now, double beats);
    // One key's rays, peaking at `at` (animation seconds).
    void playKey(const RayKey& key, double at);
    void playBeat(double strength, double at);
    // `count` rays evenly round `ring` from `angle` (or one at a free spot if
    // there is no angle), peaking at `at` after lighting up over `attack` seconds.
    void burst(int ring, int count, double angle, double life, double gain, double carryOn, double attack,
               double at);
    // angle < 0: a free random spot; otherwise the spot, relighting any ray
    // already there. rise: see Flash. clearPath: keep off every ray still
    // showing, on any ring, so no beam crosses another.
    bool addFlash(int ring, double born, double life, double gain, double carryOn, double angle = -1,
                  double rise = 0.12, bool clearPath = false);

    QVector<Flash> m_flashes;
    double m_nextFlash = 0;

    const ScanMusic* m_music = nullptr;
    // Playing the ray timeline (RayKeys).
    int m_nextKey = 0;            // the next key to schedule
    double m_scheduledUntil = 0;  // track seconds scheduled so far
};
