#include "ui/chart/sunburst_painting.h"
#include "core/app_types.h"
#include "ui/chart/disco_ball.h"
#include "ui/chart/ring_geometry.h"
#include "ui/chart/sunburst_layout.h"
#include "ui/style/theme.h"
#include <QBrush>
#include <QColor>
#include <QFont>
#include <QFontMetricsF>
#include <QImage>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QRadialGradient>
#include <QRect>
#include <QRectF>
#include <QStringList>
#include <QTextBoundaryFinder>
#include <QTransform>
#include <algorithm>
#include <cmath>

using RingGeometry::CornerRadius;
using RingGeometry::Pi;
using RingGeometry::polar;
using RingGeometry::Rings;

namespace {

// Top light, Screen mode (picked on the design canvas: light 50%, shadow 75%).
constexpr double LightAmount = 0.5;
constexpr double ShadowAmount = 0.75;
constexpr double LightSpan = 280.0;   // gradient runs from y-280 to y+280 (view box units)

QColor brighten(const QColor& c, double f) {
    const auto ch = [f](float n) { return static_cast<float>(std::min(1.0, n * f)); };
    return QColor::fromRgbF(ch(c.redF()), ch(c.greenF()), ch(c.blueF()));
}

// The color screened over itself, `s` of the way: lighter, same hue.
QColor screenLit(const QColor& c, double s) {
    auto ch = [s](float n) { return static_cast<float>(n + s * ((1 - (1 - n) * (1 - n)) - n)); };
    return QColor::fromRgbF(ch(c.redF()), ch(c.greenF()), ch(c.blueF()));
}

// The color multiplied by itself and dimmed, `sh` of the way: darker, same hue.
QColor screenShade(const QColor& c, double sh) {
    auto ch = [sh](float n) { return static_cast<float>(n * (1 - sh * (1 - n)) * (1 - 0.4 * sh)); };
    return QColor::fromRgbF(ch(c.redF()), ch(c.greenF()), ch(c.blueF()));
}

QBrush stripeBrush(const QColor& base, const QColor& stripe, double period, double stripeWidth) {
    // Drawn at 4x and scaled down so the 45-degree stripes stay smooth.
    const int k = 4;
    const int n = static_cast<int>(std::lround(period * k));
    QImage img(n, n, QImage::Format_ARGB32_Premultiplied);
    img.fill(base);
    QPainter p(&img);
    p.fillRect(QRectF(0, 0, stripeWidth * k, n), stripe);
    p.end();
    QBrush brush(img);
    QTransform t;
    t.rotate(45);
    t.scale(1.0 / k, 1.0 / k);
    brush.setTransform(t);
    return brush;
}

const QBrush& freeBrush() {
    static const QBrush b = stripeBrush(Theme::FreeStripeBase, Theme::FreeStripe, 7, 2.5);
    return b;
}

const QBrush& inaccessibleBrush() {
    static const QBrush b = stripeBrush(Theme::Warn, Theme::InaccessibleStripe, 9, 4);
    return b;
}

QPainterPath segmentPath(const ArcSegment& seg, QPointF c, double s) {
    const double r0 = Rings[seg.depth - 1][0] * s;
    const double r1 = Rings[seg.depth - 1][1] * s;
    const double pad = seg.sweepAngle > 0.02 ? 0.002 : 0.0;
    const double a0 = seg.startAngle + pad;
    double a1 = seg.startAngle + seg.sweepAngle - pad;
    if (a1 - a0 >= 2 * Pi - 1e-4) a1 = a0 + 2 * Pi - 1e-4;
    return RingGeometry::ringBlock(c, r0, r1, a0, a1, CornerRadius * s);
}

// One light from above across the whole chart: the color screened over
// itself at the top, its own color across the middle, multiplied by itself at
// the bottom. Hue is kept throughout. Stripes for free space and [Inaccessible].
QBrush segmentBrush(const ArcSegment& seg, QPointF c, double s, bool lit) {
    if (seg.kind == ScanNodeKind::FreeSpace) return freeBrush();
    if (seg.kind == ScanNodeKind::Inaccessible) return inaccessibleBrush();
    const QColor base = lit ? brighten(seg.color, 1.18) : seg.color;
    QLinearGradient g(QPointF(c.x(), c.y() - LightSpan * s), QPointF(c.x(), c.y() + LightSpan * s));
    g.setColorAt(0.0, screenLit(base, LightAmount));
    g.setColorAt(0.5, base);
    g.setColorAt(1.0, screenShade(base, ShadowAmount));
    return QBrush(g);
}

// Splits text into user-perceived characters so accents and emoji stay whole.
QStringList graphemes(const QString& text) {
    QStringList out;
    QTextBoundaryFinder f(QTextBoundaryFinder::Grapheme, text);
    qsizetype prev = 0;
    for (qsizetype pos = f.toNextBoundary(); pos != -1; pos = f.toNextBoundary()) {
        out.append(text.mid(prev, pos - prev));
        prev = pos;
    }
    return out;
}

// The text of a label fitted to `room` pixels: elided, or empty if too little
// of it would show.
QString fittedText(const QString& name, const QFontMetricsF& fm, double room) {
    if (room < fm.horizontalAdvance(QStringLiteral("MMM"))) return {};
    if (fm.horizontalAdvance(name) <= room) return name;
    const QString text = fm.elidedText(name, Qt::ElideRight, room);
    // Two characters and an ellipsis say nothing; leave the block blank.
    return text.size() < 4 ? QString() : text;
}

// The glyph outlines of `text` along the ring's middle (radius `midR`),
// centered on angle `mid`. Filled with antialiasing: rotated drawText snaps
// glyphs to the pixel grid and looks jagged.
QPainterPath curvedText(const QString& text, const QFont& font, QPointF c, double midR, double mid) {
    const QFontMetricsF fm(font);
    // Bottom half reads left to right too: run the text counter-clockwise.
    const bool flipped = mid > Pi / 2.0 && mid < 3 * Pi / 2.0;
    const double dir = flipped ? -1.0 : 1.0;
    double a = mid - dir * fm.horizontalAdvance(text) / midR / 2.0;
    const double baseline = (fm.ascent() - fm.descent()) / 2.0;
    QPainterPath textPath;
    const QStringList chars = graphemes(text);
    for (const QString& ch : chars) {
        const double w = fm.horizontalAdvance(ch);
        const double ac = a + dir * w / midR / 2.0;
        QPainterPath glyph;
        glyph.addText(-w / 2.0, baseline, font, ch);
        QTransform t;
        t.translate(polar(c, midR, ac).x(), polar(c, midR, ac).y());
        t.rotate(ac * 180.0 / Pi + (flipped ? 180.0 : 0.0));
        textPath.addPath(t.map(glyph));
        a += dir * w / midR;
    }
    return textPath;
}

// White text with a soft drop shadow and a thin dark outline, so it reads on
// bright and dark blocks alike.
void paintLabelText(QPainter& p, const QPainterPath& textPath, double fs, bool free) {
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(Theme::withAlpha(Qt::black, 40), 2.2 * fs, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPath(textPath.translated(0, 0.9 * fs));
    // A faint halo: a wide, very light stroke under a narrower, slightly darker one.
    p.setPen(QPen(Theme::withAlpha(Theme::LabelHalo, free ? 18 : 28), 2.6 * fs, Qt::SolidLine, Qt::RoundCap,
                  Qt::RoundJoin));
    p.drawPath(textPath);
    p.setPen(QPen(Theme::withAlpha(Theme::LabelHalo, free ? 30 : 45), 1.3 * fs, Qt::SolidLine, Qt::RoundCap,
                  Qt::RoundJoin));
    p.drawPath(textPath);
    p.setPen(Qt::NoPen);
    p.fillPath(textPath, free ? Theme::TextSoft : QColor(Qt::white));
}

} // namespace

namespace SunburstPainting {

void paintSegment(QPainter& p, const ArcSegment& seg, QPointF c, double s, bool lit) {
    const QPainterPath path = segmentPath(seg, c, s);
    if (lit) {
        // Soft glow around the hovered block.
        p.setBrush(Qt::NoBrush);
        for (int i = 3; i >= 1; --i) {
            p.setPen(QPen(Theme::withAlpha(Qt::white, 14 * (4 - i)), (2 + i * 3) * s, Qt::SolidLine,
                          Qt::RoundCap, Qt::RoundJoin));
            p.drawPath(path);
        }
    }
    p.setBrush(segmentBrush(seg, c, s, lit));
    p.setPen(QPen(Theme::Window, std::clamp(2.0 * s, 1.2, 3.0)));
    p.drawPath(path);
    if (lit && (seg.kind == ScanNodeKind::FreeSpace || seg.kind == ScanNodeKind::Inaccessible)) {
        p.setPen(Qt::NoPen);
        p.setBrush(Theme::withAlpha(Qt::white, 40));
        p.drawPath(path);
    }
}

Label makeLabel(const ArcSegment& seg, QPointF c, double s, qreal dpr) {
    if (seg.depth < 1 || seg.isSmallGroup || seg.name.isEmpty()) return {};
    const double r0 = Rings[seg.depth - 1][0], r1 = Rings[seg.depth - 1][1];
    const double midR = (r0 + r1) / 2.0 * s;
    const double thickness = (r1 - r0) * s;

    const double fs = std::clamp(s, 0.7, 1.5);
    const int px = int(std::lround((seg.depth <= 2 ? 11.5 : 10.5) * fs));
    if (px < 8) return {};
    QFont font = Theme::font(px, QFont::DemiBold);
    font.setHintingPreference(QFont::PreferNoHinting);   // smooth at any angle
    const QFontMetricsF fm(font);
    if (fm.height() > thickness - 4 * fs) return {};

    // Room along the ring's middle, less the rounded corners and a little air.
    const QString text = fittedText(seg.name, fm, seg.sweepAngle * midR - 2 * (CornerRadius + 4) * s);
    if (text.isEmpty()) return {};
    const QPainterPath textPath = curvedText(text, font, c, midR, seg.startAngle + seg.sweepAngle / 2.0);
    if (textPath.isEmpty()) return {};

    // Room for the strokes, and the shadow under them.
    const QRectF bounds = textPath.boundingRect().adjusted(-2 * fs, -2 * fs, 2 * fs, 3 * fs);
    const QRect device = QRectF(bounds.topLeft() * dpr, bounds.size() * dpr).toAlignedRect();
    Label label;
    label.at = device.topLeft();
    label.image = QImage(device.size(), QImage::Format_ARGB32_Premultiplied);
    label.image.fill(Qt::transparent);
    QPainter p(&label.image);
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(-QPointF(device.topLeft()));
    p.scale(dpr, dpr);
    paintLabelText(p, textPath, fs, seg.kind == ScanNodeKind::FreeSpace);
    return label;
}

void paintTicks(QPainter& p, QPointF c, double s) {
    const QPen minor(Theme::TickMinor, 1.0);
    const QPen major(Theme::TickMajor, 1.5);
    for (int i = 0; i < 120; ++i) {
        const double a = i / 120.0 * 2 * Pi;
        const bool isMajor = i % 10 == 0;
        p.setPen(isMajor ? major : minor);
        p.drawLine(polar(c, 287 * s, a), polar(c, (isMajor ? 298 : 293) * s, a));
    }
}

void paintCenterDisc(QPainter& p, QPointF c, double s, double discoTime) {
    const double R = RingGeometry::CenterRadius * s;
    QRadialGradient g(QPointF(c.x(), c.y() - 0.2 * R), 1.09 * R);
    g.setColorAt(0, Theme::CenterTop);
    g.setColorAt(1, Theme::CenterBottom);
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawEllipse(c, R, R);
    p.save();
    p.setOpacity(0.16);
    paintDiscoBall(p, c, s, discoTime);
    p.restore();
    p.setPen(QPen(Theme::CenterRim, 1));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(c, R - 0.5, R - 0.5);
}

void blit(QPainter& p, QPoint at, const QImage& image, qreal dpr) {
    // In device pixels, the image lands on whole pixels and is copied, not resampled.
    const QTransform logical = p.worldTransform();
    p.setWorldTransform(QTransform::fromScale(1 / dpr, 1 / dpr));
    p.drawImage(at, image);
    p.setWorldTransform(logical);
}

} // namespace SunburstPainting
