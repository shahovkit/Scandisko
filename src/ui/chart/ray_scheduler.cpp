#include "ui/chart/ray_scheduler.h"
#include "audio/ray_keys.h"
#include "audio/scan_music.h"
#include "core/file_types.h"
#include "ui/chart/ring_geometry.h"
#include "ui/style/palette.h"
#include <QColor>
#include <QRandomGenerator>
#include <QVector>
#include <algorithm>
#include <cmath>
#include <iterator>

using RingGeometry::Pi;

namespace {

// How early a ray peaks before its key, so it lands with the sound.
constexpr double RayLeadSeconds = 0.020;
// Rays round the outer ring for a loud sung note.
constexpr int VoiceRays = 8;

// Where a note's ray lands: two octaves around the dial, so a melody moving
// up a semitone moves its ray a step (15°) clockwise. -1 without a pitch.
double pitchAngle(int pitch) {
    return pitch < 0 ? -1 : (pitch % 24) / 24.0 * 2 * Pi;
}

} // namespace

void RayScheduler::advance(double now) {
    m_flashes.erase(std::remove_if(m_flashes.begin(), m_flashes.end(),
                                   [now](const Flash& f) { return now > f.born + f.life; }),
                    m_flashes.end());
    double beats = 0;
    if (m_music && m_music->beatPosition(beats)) {
        spawnToMusic(now, beats);
    } else if (!m_music || !m_music->available()) {
        spawnAtRandom(now);
    }
    // With music that is paused, the rays rest.
}

// Without music: a steady, random sparkle.
void RayScheduler::spawnAtRandom(double now) {
    // After a pause, start fresh rather than firing everything that was missed.
    if (m_nextFlash < now - 0.5) m_nextFlash = now;
    auto* rng = QRandomGenerator::global();
    while (m_nextFlash <= now) {
        const double born = m_nextFlash;
        m_nextFlash += 0.05 + rng->generateDouble() * 0.09;
        if (m_flashes.size() >= 14) continue;
        // Rings 2 to 4, the innermost left dark; the inner ones get more
        // blocks, as in a real chart.
        const int ring = 1 + std::min(2, int(rng->generateDouble() * rng->generateDouble() * 3.45));
        // One block per line out from the ball until it is gone: no ray
        // carrying on to the block behind, and none crossing another's path.
        addFlash(ring, born, 0.45 + rng->generateDouble() * 0.35, 1.0, 0, -1, 0.12, true);
    }
}

// With music: rays fire on the keys of the scan music's timeline (RayKeys,
// made from the music's parts); playKey() gives each part its look.
void RayScheduler::spawnToMusic(double now, double beats) {
    const QVector<RayKey>& keys = RayKeys::instance().keys;
    if (keys.isEmpty()) {
        spawnAtRandom(now);
        return;
    }
    m_nextFlash = now;
    // Rays are scheduled this far ahead, so a key between two frames still
    // starts on time, and a ray set to peak early can.
    const double lead = RayLeadSeconds;
    const double lookahead = 0.05 + std::max(0.0, lead);
    const double position = ScanMusic::FirstBeat + beats * ScanMusic::BeatSeconds;   // seconds
    const double ahead = position + lookahead;

    auto firstAfter = [&keys](double t) {
        return int(std::upper_bound(keys.begin(), keys.end(), t,
                                    [](double v, const RayKey& k) { return v < k.time; })
                   - keys.begin());
    };
    if (position < m_scheduledUntil - lookahead - 0.1 || position > m_scheduledUntil + 0.5) {
        // A jump (a new scan, a seek, the track looping): pick up from here.
        m_nextKey = firstAfter(position - 0.001);
    }
    m_scheduledUntil = ahead;

    for (; m_nextKey < keys.size() && keys[m_nextKey].time <= ahead; ++m_nextKey) {
        const RayKey& k = keys[m_nextKey];
        playKey(k, now + (k.time - position) - lead);
    }
}

//   Beat     the 126 BPM pulse: long rays out to the two outer rings (each
//            ray picks one) at random spots, but spread round the dial; one
//            more on a bar's first beat.
//   Piano    one ray where its pitch points, on the middle rings.
//   Strings  the same, outer, swelling in more slowly and lasting longer.
//   Voice    a crown of rays round both outer rings at once, on the first
//            note of each sung line.
//   Guitar   a ray where its pitch points and its mirror opposite, quick and
//            bright, lower notes inner: the dial dances to the solo.
void RayScheduler::playKey(const RayKey& k, double at) {
    const double s = k.strength;
    const double held = std::clamp(double(k.length), 0.0, 1.0);

    switch (k.lane) {
    case RayKeys::Beat: playBeat(s, at); break;
    case RayKeys::Piano:
        burst(k.pitch >= 72 ? 2 : 1, 1, pitchAngle(k.pitch), 0.3 + std::min(held, 0.4), 0.45 + 0.55 * s, 0.35,
              0.02, at);
        break;
    case RayKeys::Strings:
        burst(k.pitch >= 72 ? 3 : 2, 1, pitchAngle(k.pitch), 0.45 + std::min(held, 0.6), 0.35 + 0.6 * s, 0.25,
              0.1, at);
        break;
    case RayKeys::Voice: {
        const int count = std::max(3, int(std::lround(VoiceRays * (0.5 + 0.5 * s))));
        const double angle =
            k.pitch >= 0 ? pitchAngle(k.pitch) : QRandomGenerator::global()->generateDouble() * 2 * Pi;
        const double life = 0.35 + std::min(held, 0.45);
        burst(3, count, angle, life, 0.5 + 0.5 * s, 0, 0.03, at);
        burst(2, std::max(2, count / 2), angle + Pi / count, life * 0.85, 0.4 + 0.5 * s, 0, 0.03, at);
        break;
    }
    case RayKeys::Guitar: {
        const int ring = k.pitch < 0 ? 2 : k.pitch < 52 ? 1 : k.pitch < 67 ? 2 : 3;
        burst(ring, 2, pitchAngle(k.pitch), 0.3 + std::min(held, 0.3), 0.6 + 0.4 * s, 0.5 * s, 0.015, at);
        break;
    }
    default: break;
    }
}

void RayScheduler::playBeat(double strength, double at) {
    auto* rng = QRandomGenerator::global();
    const int count = strength >= 0.95 ? 4 : 3;
    const double life = 0.4, attack = 0.03;
    // Each ray anywhere in its own share of the dial, so they never bunch
    // up; the shares start somewhere new each beat.
    const double base = rng->generateDouble() * 2 * Pi;
    for (int i = 0; i < count; ++i) {
        const double angle = base + (i + 0.1 + 0.8 * rng->generateDouble()) * 2 * Pi / count;
        addFlash(2 + rng->bounded(2), at - attack, life, 0.5 + 0.5 * strength, 0, angle, attack / life);
    }
}

void RayScheduler::burst(int ring, int count, double angle, double life, double gain, double carryOn,
                         double attack, double at) {
    attack = std::min(attack, life * 0.5);
    if (angle < 0 && count > 1) angle = QRandomGenerator::global()->generateDouble() * 2 * Pi;
    for (int i = 0; i < count; ++i)
        addFlash(ring, at - attack, life, gain, carryOn, angle < 0 ? -1 : angle + i * 2 * Pi / count,
                 attack / life);
}

// A ray onto `ring` at `angle` (relighting any ray already there), or at a
// free random spot; sometimes it carries on and lights the block behind it too.
bool RayScheduler::addFlash(int ring, double born, double life, double gain, double carryOn, double angle,
                            double rise, bool clearPath) {
    static const ColorKey keys[] = {
        ColorKey::Folder,  ColorKey::Folder,   ColorKey::Video, ColorKey::Image,      ColorKey::Audio,
        ColorKey::Archive, ColorKey::Document, ColorKey::Code,  ColorKey::Executable, ColorKey::Database,
    };
    auto* rng = QRandomGenerator::global();
    // Whether `f` is in the way of a ray onto `ring` at a0..a0+sweep born at
    // `from`: lighting that spot of the ring, mostly faded rays aside; or with a
    // clear path, showing at all anywhere along the way, as every beam starts
    // at the ball.
    auto overlapping = [clearPath](const Flash& f, int onRing, double a0, double sweep, double from) {
        if (clearPath ? f.born + f.life < from : f.ring != onRing || f.born + f.life * 0.6 < from)
            return false;
        const double d = std::remainder(a0 + sweep / 2 - (f.start + f.sweep / 2), 2 * Pi);
        return std::abs(d) < (sweep + f.sweep) / 2 + 0.04;
    };
    auto overlaps = [&](int onRing, double a0, double sweep, double from) {
        return std::any_of(m_flashes.begin(), m_flashes.end(),
                           [&](const Flash& f) { return overlapping(f, onRing, a0, sweep, from); });
    };

    // Inner rings get wider blocks, as in a real chart.
    const double maxSweep = (0.75 - ring * 0.13), minSweep = 0.12;
    const double sweep = minSweep + std::pow(rng->generateDouble(), 1.6) * (maxSweep - minSweep);
    double a0 = angle >= 0 ? std::fmod(angle - sweep / 2 + 4 * Pi, 2 * Pi) : rng->generateDouble() * 2 * Pi;
    if (angle >= 0) {
        // A placed ray: it takes the spot from whatever lit it before.
        m_flashes.erase(std::remove_if(m_flashes.begin(), m_flashes.end(),
                                       [&](const Flash& f) {
                                           return f.born < born && overlapping(f, ring, a0, sweep, born);
                                       }),
                        m_flashes.end());
    } else {
        for (int tries = 0; tries < 4 && overlaps(ring, a0, sweep, born); ++tries)
            a0 = rng->generateDouble() * 2 * Pi;
    }
    if (m_flashes.size() >= 48 || overlaps(ring, a0, sweep, born)) return false;

    const QColor color = keyColor(keys[rng->bounded(int(std::size(keys)))]);
    // The block behind, if the ray carries on: checked before the ray itself
    // is added, which is in its way but belongs to it.
    bool carries = false;
    Flash behind{};
    if (ring < 3 && rng->generateDouble() < carryOn) {
        const double inner = sweep * (0.45 + rng->generateDouble() * 0.4);
        const double outerA0 = a0 + rng->generateDouble() * (sweep - inner);
        behind = {ring + 1, outerA0, inner, color, born + 0.05, life * 0.85, gain * 0.9, rise, {}, {}};
        carries = !overlaps(ring + 1, outerA0, inner, born);
    }
    m_flashes.append({ring, a0, sweep, color, born, life, gain, rise, {}, {}});
    if (carries) m_flashes.append(behind);
    return true;
}
