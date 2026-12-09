#include "ui/chart/ray_scheduler.h"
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

void RayScheduler::advance(double now) {
    m_flashes.erase(std::remove_if(m_flashes.begin(), m_flashes.end(),
                                   [now](const Flash& f) { return now > f.born + f.life; }),
                    m_flashes.end());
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
        addFlash(ring, born, 0.45 + rng->generateDouble() * 0.35);
    }
}

// A ray onto a free random spot of `ring`: one block per line out from the
// ball until it is gone, none crossing another's path.
void RayScheduler::addFlash(int ring, double born, double life) {
    static const ColorKey keys[] = {
        ColorKey::Folder,  ColorKey::Folder,   ColorKey::Video, ColorKey::Image,      ColorKey::Audio,
        ColorKey::Archive, ColorKey::Document, ColorKey::Code,  ColorKey::Executable, ColorKey::Database,
    };
    auto* rng = QRandomGenerator::global();
    // Whether a ray still showing at `born` is in the way, anywhere along the
    // path to a0..a0+sweep, as every beam starts at the ball.
    auto overlaps = [this, born](double a0, double sweep) {
        return std::any_of(m_flashes.begin(), m_flashes.end(), [&](const Flash& f) {
            if (f.born + f.life < born) return false;
            const double d = std::remainder(a0 + sweep / 2 - (f.start + f.sweep / 2), 2 * Pi);
            return std::abs(d) < (sweep + f.sweep) / 2 + 0.04;
        });
    };

    // Inner rings get wider blocks, as in a real chart.
    const double maxSweep = (0.75 - ring * 0.13), minSweep = 0.12;
    const double sweep = minSweep + std::pow(rng->generateDouble(), 1.6) * (maxSweep - minSweep);
    double a0 = rng->generateDouble() * 2 * Pi;
    for (int tries = 0; tries < 4 && overlaps(a0, sweep); ++tries) a0 = rng->generateDouble() * 2 * Pi;
    if (overlaps(a0, sweep)) return;

    const QColor color = keyColor(keys[rng->bounded(int(std::size(keys)))]);
    m_flashes.append({ring, a0, sweep, color, born, life, 1.0, 0.12, {}, {}});
}
