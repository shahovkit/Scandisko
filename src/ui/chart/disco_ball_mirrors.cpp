#include "ui/chart/disco_ball_mirrors.h"
#include "ui/chart/disco_ball.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

// Pixel by pixel pays off only 4 pixels at a time (SSE2, on every x86-64).
// Elsewhere (ARM) it is slower than the shapes, so the shapes it is.
#if defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
#include <emmintrin.h>

namespace {

constexpr double Pi = 3.14159265358979323846;
constexpr int Rows = 12, Columns = 24;
constexpr std::size_t Mirrors = std::size_t{Rows} * Columns;
constexpr double ColumnTurn = 2 * Pi / Columns;
constexpr double RowTurn = Pi / Rows;
constexpr double Gap = .009;   // each side of a mirror, radians, as paintDiscoBallTiles()
const QColor Body(0x18, 0x21, 0x35);

// Each mirror's colour at `seconds`, as paintDiscoBallTiles() picks it (the
// body's colour for those round the back).
void mirrorColours(double seconds, std::array<QRgb, Mirrors>& out) {
    const double phase = std::fmod(seconds * 0.38, 2 * Pi);
    for (int row = 0; row < Rows; ++row) {
        const double lat0 = -Pi / 2 + row * RowTurn + Gap;
        const double lat1 = -Pi / 2 + (row + 1) * RowTurn - Gap;
        for (int col = 0; col < Columns; ++col) {
            double lon0 = std::remainder(-Pi + col * ColumnTurn + phase + Gap, 2 * Pi);
            double lon1 = lon0 + ColumnTurn - 2 * Gap;
            if (lon0 >= Pi / 2 || lon1 <= -Pi / 2) {
                out[row * Columns + col] = Body.rgb();
                continue;
            }
            lon0 = std::max(lon0, -Pi / 2);
            lon1 = std::min(lon1, Pi / 2);
            out[row * Columns + col] =
                discoBallMirrorColour(row, col, (lat0 + lat1) / 2, (lon0 + lon1) / 2, seconds);
        }
    }
}

} // namespace

void DiscoBallMirrors::clear() {
    m_image = QImage();
    m_index = {};
    m_lon = m_pxPerLon = m_latEdge = m_cover = m_rowBase = {};
    m_dpr = 0;
}

void DiscoBallMirrors::build() {
    const double cx = m_c.x() * m_dpr + m_grid.x(), cy = m_c.y() * m_dpr + m_grid.y();
    const double R = 101 * m_s * m_dpr;
    m_at = QPoint(int(std::floor(cx - R)) - 2, int(std::floor(cy - R)) - 2);
    const int side = int(std::ceil(2 * R)) + 5;
    m_image = QImage(side, side, QImage::Format_ARGB32_Premultiplied);
    m_image.fill(Qt::transparent);   // pixels off the ball stay so
    m_index.clear();
    m_lon.clear();
    m_pxPerLon.clear();
    m_latEdge.clear();
    m_cover.clear();
    m_rowBase.clear();
    const int stride = static_cast<int>(m_image.bytesPerLine() / 4);
    for (int y = 0; y < side; ++y) {
        for (int x = 0; x < side; ++x) {
            // Where the pixel's centre lands on the sphere (seen straight on).
            const double X = (m_at.x() + x + 0.5 - cx) / R, Y = (m_at.y() + y + 0.5 - cy) / R;
            const double cover = std::clamp((1 - std::sqrt(X * X + Y * Y)) * R + 0.5, 0.0, 1.0);
            if (cover <= 0) continue;
            const double Yc = std::clamp(Y, -0.99999, 0.99999);
            const double lat = std::asin(Yc), cl = std::cos(lat);
            const double lon = std::asin(std::clamp(X / cl, -0.99999, 0.99999)), clon = std::cos(lon);
            // How many pixels a radian of latitude, and of longitude, spans here:
            // the distance to a mirror's edge in pixels, for smooth edges.
            const double pxPerLat = R * cl;
            const double gx = 1 / (cl * clon) / R, gy = (X * Yc / (cl * cl * cl)) / clon / R;
            const double pxPerLon = 1 / std::sqrt(gx * gx + gy * gy);
            const double up = lat + Pi / 2;
            const int row = std::clamp(int(up / RowTurn), 0, Rows - 1);
            const double fr = up - row * RowTurn;
            m_index.push_back(y * stride + x);
            m_lon.push_back(float(lon));
            m_pxPerLon.push_back(float(pxPerLon));
            m_latEdge.push_back(float(std::min(fr - Gap, RowTurn - Gap - fr) * pxPerLat));
            m_cover.push_back(float(cover));
            m_rowBase.push_back(float(row * Columns));
        }
    }
    while (m_index.size() % 4) {   // padding: the corner pixel, off the ball
        m_index.push_back(0);
        m_lon.push_back(0);
        m_pxPerLon.push_back(1);
        m_latEdge.push_back(0);
        m_cover.push_back(0);
        m_rowBase.push_back(0);
    }
}

void DiscoBallMirrors::paint(QPainter& p, QPointF c, double s, double seconds, qreal dpr, QPointF grid) {
    if (m_image.isNull() || c != m_c || s != m_s || dpr != m_dpr || grid != m_grid) {
        m_c = c;
        m_s = s;
        m_dpr = dpr;
        m_grid = grid;
        build();
    }

    // The mirrors' colours, less the body's.
    std::array<QRgb, Mirrors> colour{};
    mirrorColours(seconds, colour);
    const auto br = static_cast<float>(Body.red()), bg = static_cast<float>(Body.green()),
               bb = static_cast<float>(Body.blue());
    alignas(16) float dr[Mirrors], dg[Mirrors], db[Mirrors];
    for (int i = 0; i < Rows * Columns; ++i) {
        dr[i] = qRed(colour[i]) - br;
        dg[i] = qGreen(colour[i]) - bg;
        db[i] = qBlue(colour[i]) - bb;
    }

    // Each pixel: its longitude, turned, gives its column of mirrors (u / P)
    // and how far it is into it (fu); within a mirror it takes the mirror's
    // colour, in the gaps the body's, blended over the pixel at the edges.
    const float P = float(ColumnTurn);
    const float base = float(Pi - std::fmod(seconds * 0.38, 2 * Pi) + 4 * Pi);   // keeps u > 0
    QRgb* bits = reinterpret_cast<QRgb*>(m_image.bits());
    const size_t n = m_index.size();
    const __m128 vBase = _mm_set1_ps(base), vP = _mm_set1_ps(P), vInvP = _mm_set1_ps(1 / P);
    const __m128 vGap = _mm_set1_ps(float(Gap)), vPGap = _mm_set1_ps(P - float(Gap)),
                 vHalf = _mm_set1_ps(0.5f);
    const __m128 vZero = _mm_setzero_ps(), vOne = _mm_set1_ps(1), v24 = _mm_set1_ps(Columns);
    const __m128 vInv24 = _mm_set1_ps(1.0f / Columns), vNudge = _mm_set1_ps(1e-4f);
    const __m128 vBr = _mm_set1_ps(br), vBg = _mm_set1_ps(bg), vBb = _mm_set1_ps(bb), v255 = _mm_set1_ps(255);
    for (size_t i = 0; i < n; i += 4) {
        const __m128 u = _mm_add_ps(_mm_loadu_ps(&m_lon[i]), vBase);
        const __m128 kf = _mm_cvtepi32_ps(_mm_cvttps_epi32(_mm_mul_ps(u, vInvP)));
        const __m128 fu = _mm_sub_ps(u, _mm_mul_ps(kf, vP));
        const __m128 lonEdge =
            _mm_mul_ps(_mm_min_ps(_mm_sub_ps(fu, vGap), _mm_sub_ps(vPGap, fu)), _mm_loadu_ps(&m_pxPerLon[i]));
        const __m128 edge = _mm_min_ps(lonEdge, _mm_loadu_ps(&m_latEdge[i]));
        const __m128 on = _mm_min_ps(_mm_max_ps(_mm_add_ps(edge, vHalf), vZero), vOne);
        const __m128 turns = _mm_cvtepi32_ps(_mm_cvttps_epi32(_mm_add_ps(_mm_mul_ps(kf, vInv24), vNudge)));
        const __m128 col = _mm_sub_ps(kf, _mm_mul_ps(turns, v24));
        alignas(16) int idx[4];
        _mm_store_si128(reinterpret_cast<__m128i*>(idx),
                        _mm_cvttps_epi32(_mm_add_ps(_mm_add_ps(col, _mm_loadu_ps(&m_rowBase[i])), vHalf)));
        const __m128 tr = _mm_setr_ps(dr[idx[0]], dr[idx[1]], dr[idx[2]], dr[idx[3]]);
        const __m128 tg = _mm_setr_ps(dg[idx[0]], dg[idx[1]], dg[idx[2]], dg[idx[3]]);
        const __m128 tb = _mm_setr_ps(db[idx[0]], db[idx[1]], db[idx[2]], db[idx[3]]);
        const __m128 a = _mm_loadu_ps(&m_cover[i]);
        const __m128i r = _mm_cvtps_epi32(_mm_mul_ps(_mm_add_ps(vBr, _mm_mul_ps(on, tr)), a));
        const __m128i g = _mm_cvtps_epi32(_mm_mul_ps(_mm_add_ps(vBg, _mm_mul_ps(on, tg)), a));
        const __m128i b = _mm_cvtps_epi32(_mm_mul_ps(_mm_add_ps(vBb, _mm_mul_ps(on, tb)), a));
        const __m128i al = _mm_cvtps_epi32(_mm_mul_ps(a, v255));
        const __m128i px = _mm_or_si128(_mm_or_si128(_mm_slli_epi32(al, 24), _mm_slli_epi32(r, 16)),
                                        _mm_or_si128(_mm_slli_epi32(g, 8), b));
        alignas(16) quint32 out[4];
        _mm_store_si128(reinterpret_cast<__m128i*>(out), px);
        for (int j = 0; j < 4; ++j) bits[m_index[i + j]] = out[j];
    }

    // Drawn in device pixels, so it is copied, not resampled.
    const QTransform logical = p.worldTransform();
    p.setWorldTransform(QTransform::fromScale(1 / dpr, 1 / dpr));
    p.drawImage(QPointF(m_at) - grid, m_image);
    p.setWorldTransform(logical);
}

#else

void DiscoBallMirrors::paint(QPainter& p, QPointF c, double s, double seconds, qreal, QPointF) {
    paintDiscoBallTiles(p, c, s, seconds);
}

void DiscoBallMirrors::clear() {}

#endif
