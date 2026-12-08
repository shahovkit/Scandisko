#include "sunburst_widget.h"
#include "chart_colors.h"
#include "disco_ball.h"
#include "i18n/strings.h"
#include "widgets/theme.h"
#include <QPainter>
#include <QMouseEvent>
#include <QContextMenuEvent>
#include <QImage>
#include <QTextBoundaryFinder>
#include <cmath>
#include <algorithm>

namespace {

constexpr double Pi = 3.14159265358979323846;

// Geometry in the design's 600x600 view box; scaled to the widget.
constexpr double ViewBox = 600.0;
constexpr double CenterRadius = 102.0;
constexpr int RingCount = 4;
constexpr double Rings[RingCount][2] = {{110, 160}, {164, 208}, {212, 246}, {250, 280}};
constexpr double CornerRadius = 6.0;
constexpr double SmallItemThreshold = 0.003;

const QColor White(255, 255, 255);

QPointF polar(QPointF c, double r, double a) {
    // a: 0 = 12 o'clock, clockwise (screen y grows downward).
    const double t = a - Pi / 2.0;
    return {c.x() + r * std::cos(t), c.y() + r * std::sin(t)};
}

void arcTo(QPainterPath& path, QPointF c, double r, double from, double to) {
    const QRectF rect(c.x() - r, c.y() - r, 2 * r, 2 * r);
    path.arcTo(rect, -(from - Pi / 2.0) * 180.0 / Pi, -(to - from) * 180.0 / Pi);
}

QColor brighten(const QColor& c, double f) {
    const auto ch = [f](float n) { return static_cast<float>(std::min(1.0, n * f)); };
    return QColor::fromRgbF(ch(c.redF()), ch(c.greenF()), ch(c.blueF()));
}

// Top light, Screen mode (picked on the design canvas: light 50%, shadow 75%).
constexpr double LightAmount = 0.5;
constexpr double ShadowAmount = 0.75;
constexpr double LightSpan = 280.0;   // gradient runs from y-280 to y+280 (view box units)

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
    static const QBrush b = stripeBrush(QColor(0x13, 0x18, 0x22), QColor(0x24, 0x2C, 0x3C), 7, 2.5);
    return b;
}

const QBrush& inaccessibleBrush() {
    static const QBrush b = stripeBrush(QColor(0xF5, 0xB8, 0x68), QColor(0xB9, 0x80, 0x2F), 9, 4);
    return b;
}

QColor folderColor(int depth, int siblingIndex) {
    QColor c = keyColor(ColorKey::Folder);
    if (depth == 1) c = Theme::blend(c, Theme::Window, 0.22);
    else if (depth == 3) c = Theme::blend(c, White, 0.12);
    else if (depth >= 4) c = Theme::blend(c, White, 0.22);
    if (siblingIndex % 2 == 1) c = Theme::blend(c, Theme::Window, 0.16);
    return c;
}

bool isSpecial(ScanNodeKind k) {
    return k == ScanNodeKind::FreeSpace || k == ScanNodeKind::Inaccessible;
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

} // namespace

SunburstWidget::SunburstWidget(QWidget* parent) : QWidget(parent) {
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void SunburstWidget::setData(ScanTree* tree, NodeIndex root,
                             const QSet<NodeIndex>& expandedSmallGroups, SizeMode mode) {
    const qint64 rootSize = (tree && root != NoNode) ? tree->size(root) : -1;
    const qint64 rootLogical = (tree && root != NoNode) ? tree->logicalSize(root) : -1;
    const bool changed = m_tree != tree || m_rootIdx != root || m_rootSize != rootSize
                         || m_rootLogicalSize != rootLogical || m_mode != mode
                         || m_expandedSmallGroups != expandedSmallGroups;
    if (!changed) return;
    m_tree = tree;
    m_rootIdx = root;
    m_rootSize = rootSize;
    m_rootLogicalSize = rootLogical;
    m_mode = mode;
    m_expandedSmallGroups = expandedSmallGroups;
    m_hoveredIndex = -1;
    m_menuIndex = -1;
    buildSegments();
    m_cacheValid = false;
    update();
    emit hoverChanged();
    emit legendChanged();
}

void SunburstWidget::setRootLabel(const QString& label) {
    if (m_rootLabel == label) return;
    m_rootLabel = label;
    update();
}

void SunburstWidget::setShowLabels(bool on) {
    if (m_showLabels == on) return;
    m_showLabels = on;
    m_cacheValid = false;
    update();
}

qint64 SunburstWidget::value(const ArcSegment& seg) const {
    return m_mode == SizeMode::OnDisk ? seg.size : seg.logicalSize;
}

const ArcSegment* SunburstWidget::segment(int index) const {
    return (index >= 0 && index < m_segments.size()) ? &m_segments[index] : nullptr;
}

const ArcSegment* SunburstWidget::hoveredSegment() const {
    return segment(m_menuIndex >= 0 ? m_menuIndex : m_hoveredIndex);
}

void SunburstWidget::setMenuSegment(int index) {
    m_menuIndex = index;
    if (index < 0) {
        // The pointer has usually moved off while the menu was open.
        const QPoint local = mapFromGlobal(QCursor::pos());
        m_hoveredIndex = rect().contains(local) ? hitTest(local) : -1;
    }
    update();
    emit hoverChanged();
}

// --- Building ---

void SunburstWidget::buildSegments() {
    m_segments.clear();
    m_legendKeys.clear();
    if (!m_tree || m_rootIdx == NoNode) return;

    const QString rootName = m_tree->name(m_rootIdx);
    const ScanNodeKind rootKind = m_tree->kind(m_rootIdx);
    ArcSegment center;
    center.startAngle = 0;
    center.sweepAngle = 2 * Pi;
    center.depth = 0;
    center.name = rootName;
    center.nodeIndex = m_rootIdx;
    center.kind = rootKind;
    center.size = m_tree->size(m_rootIdx);
    center.logicalSize = m_tree->logicalSize(m_rootIdx);
    center.key = colorKey(rootKind, rootName);
    center.color = keyColor(center.key);
    m_segments.append(center);

    const qint64 rootValue = nodeValue(*m_tree, m_rootIdx, m_mode);
    if (rootValue > 0)
        addChildren(m_rootIdx, 0, 1, 0.0, 2 * Pi, rootValue);

    bool seen[static_cast<int>(ColorKey::Count)] = {};
    for (int i = 1; i < m_segments.size(); ++i)
        seen[static_cast<int>(m_segments[i].key)] = true;
    for (int k = 0; k < static_cast<int>(ColorKey::Count); ++k)
        if (seen[k]) m_legendKeys.append(static_cast<ColorKey>(k));
}

void SunburstWidget::addChildren(NodeIndex idx, int parentSeg, int depth, double a0,
                                 double sweep, qint64 referenceSize) {
    if (depth > RingCount || m_tree->childCount(idx) == 0) return;

    const double threshold = m_expandedSmallGroups.contains(idx) ? 0.0 : SmallItemThreshold;
    GroupResult grouped = groupSmallItems(*m_tree, idx, referenceSize, threshold, m_mode);

    // Free space and [Inaccessible] lead, the rest goes largest first.
    std::sort(grouped.significant.begin(), grouped.significant.end(),
              [this](NodeIndex a, NodeIndex b) {
                  const bool sa = isSpecial(m_tree->kind(a)), sb = isSpecial(m_tree->kind(b));
                  if (sa != sb) return sa;
                  return nodeValue(*m_tree, a, m_mode) > nodeValue(*m_tree, b, m_mode);
              });

    // In logical mode children can add up to more than the folder (the drive
    // root is its capacity), so share out the larger of the two.
    qint64 total = 0;
    for (NodeIndex c : grouped.significant) total += std::max<qint64>(0, nodeValue(*m_tree, c, m_mode));
    if (grouped.hasSmallGroup)
        total += m_mode == SizeMode::OnDisk ? grouped.smallGroup.size : grouped.smallGroup.logicalSize;
    const double denom = static_cast<double>(std::max(total, nodeValue(*m_tree, idx, m_mode)));
    if (denom <= 0) return;

    double a = a0;
    int folderIndex = 0;
    for (NodeIndex c : grouped.significant) {
        const qint64 v = nodeValue(*m_tree, c, m_mode);
        if (v <= 0) continue;
        const double sw = v / denom * sweep;

        ArcSegment seg;
        seg.startAngle = a;
        seg.sweepAngle = sw;
        seg.depth = depth;
        seg.name = m_tree->name(c);
        seg.nodeIndex = c;
        seg.kind = m_tree->kind(c);
        seg.size = m_tree->size(c);
        seg.logicalSize = m_tree->logicalSize(c);
        seg.key = colorKey(seg.kind, seg.name);
        seg.color = seg.key == ColorKey::Folder ? folderColor(depth, folderIndex++) : keyColor(seg.key);
        seg.parentSeg = parentSeg;
        seg.canOpen = seg.kind == ScanNodeKind::Directory && m_tree->childCount(c) > 0;
        m_segments.append(seg);
        const int segIndex = static_cast<int>(m_segments.size()) - 1;

        if (seg.kind == ScanNodeKind::Directory)
            addChildren(c, segIndex, depth + 1, a, sw, referenceSize);
        a += sw;
    }

    if (grouped.hasSmallGroup) {
        const qint64 v = m_mode == SizeMode::OnDisk ? grouped.smallGroup.size
                                                    : grouped.smallGroup.logicalSize;
        if (v > 0) {
            ArcSegment seg;
            seg.startAngle = a;
            seg.sweepAngle = v / denom * sweep;
            seg.depth = depth;
            seg.name = grouped.smallGroup.name;
            seg.kind = ScanNodeKind::File;
            seg.size = grouped.smallGroup.size;
            seg.logicalSize = grouped.smallGroup.logicalSize;
            seg.key = ColorKey::Other;
            seg.color = keyColor(ColorKey::Other);
            seg.isSmallGroup = true;
            seg.smallGroupParent = idx;
            seg.parentSeg = parentSeg;
            m_segments.append(seg);
        }
    }
}

// --- Geometry ---

double SunburstWidget::scale() const {
    return std::min(width(), height()) / ViewBox;
}

QPointF SunburstWidget::chartCenter() const {
    return {width() / 2.0, height() / 2.0};
}

QPainterPath SunburstWidget::segmentPath(const ArcSegment& seg, QPointF c, double s) const {
    const double r0 = Rings[seg.depth - 1][0] * s;
    const double r1 = Rings[seg.depth - 1][1] * s;
    const double pad = seg.sweepAngle > 0.02 ? 0.002 : 0.0;
    double a0 = seg.startAngle + pad;
    double a1 = seg.startAngle + seg.sweepAngle - pad;
    if (a1 - a0 >= 2 * Pi - 1e-4) a1 = a0 + 2 * Pi - 1e-4;

    QPainterPath path;
    const double cr = std::min({CornerRadius * s, (r1 - r0) / 2.0, (a1 - a0) * r0 / 2.0});
    if (cr < 1.0) {
        path.moveTo(polar(c, r1, a0));
        arcTo(path, c, r1, a0, a1);
        path.lineTo(polar(c, r0, a1));
        arcTo(path, c, r0, a1, a0);
        path.closeSubpath();
        return path;
    }
    const double d1 = cr / r1, d0 = cr / r0;
    path.moveTo(polar(c, r1, a0 + d1));
    arcTo(path, c, r1, a0 + d1, a1 - d1);
    path.quadTo(polar(c, r1, a1), polar(c, r1 - cr, a1));
    path.lineTo(polar(c, r0 + cr, a1));
    path.quadTo(polar(c, r0, a1), polar(c, r0, a1 - d0));
    arcTo(path, c, r0, a1 - d0, a0 + d0);
    path.quadTo(polar(c, r0, a0), polar(c, r0 + cr, a0));
    path.lineTo(polar(c, r1 - cr, a0));
    path.quadTo(polar(c, r1, a0), polar(c, r1, a0 + d1));
    path.closeSubpath();
    return path;
}

int SunburstWidget::hitTest(const QPointF& pos) const {
    if (m_segments.isEmpty()) return -1;
    const QPointF c = chartCenter();
    const double s = scale();
    if (s <= 0) return -1;
    const double dx = pos.x() - c.x(), dy = pos.y() - c.y();
    const double r = std::hypot(dx, dy) / s;
    if (r <= CenterRadius) return 0;

    int depth = 0;
    for (int i = 0; i < RingCount; ++i) {
        if (r >= Rings[i][0] - 2 && r <= Rings[i][1] + 2) {
            depth = i + 1;
            break;
        }
    }
    if (depth == 0) return -1;

    double a = std::atan2(dy, dx) + Pi / 2.0;
    if (a < 0) a += 2 * Pi;
    if (a >= 2 * Pi) a -= 2 * Pi;
    for (int i = 1; i < m_segments.size(); ++i) {
        const auto& seg = m_segments[i];
        if (seg.depth == depth && a >= seg.startAngle && a < seg.startAngle + seg.sweepAngle)
            return i;
    }
    return -1;
}

bool SunburstWidget::isRelated(int index, int hovered) const {
    if (index == hovered) return true;
    // Ancestor of the hovered segment?
    for (int p = m_segments[hovered].parentSeg; p > 0; p = m_segments[p].parentSeg)
        if (p == index) return true;
    // Descendant of it?
    for (int p = m_segments[index].parentSeg; p > 0; p = m_segments[p].parentSeg)
        if (p == hovered) return true;
    return false;
}

// --- Painting ---

void SunburstWidget::paintSegment(QPainter& p, const ArcSegment& seg, QPointF c, double s,
                                  bool lit) const {
    const QPainterPath path = segmentPath(seg, c, s);

    QBrush brush;
    if (seg.kind == ScanNodeKind::FreeSpace) {
        brush = freeBrush();
    } else if (seg.kind == ScanNodeKind::Inaccessible) {
        brush = inaccessibleBrush();
    } else {
        // One light from above across the whole chart: the color screened over
        // itself at the top, its own color across the middle, multiplied by
        // itself at the bottom. Hue is kept throughout.
        QColor base = lit ? brighten(seg.color, 1.18) : seg.color;
        QLinearGradient g(QPointF(c.x(), c.y() - LightSpan * s), QPointF(c.x(), c.y() + LightSpan * s));
        g.setColorAt(0.0, screenLit(base, LightAmount));
        g.setColorAt(0.5, base);
        g.setColorAt(1.0, screenShade(base, ShadowAmount));
        brush = QBrush(g);
    }

    if (lit) {
        // Soft glow around the hovered block.
        p.setBrush(Qt::NoBrush);
        for (int i = 3; i >= 1; --i) {
            p.setPen(QPen(QColor(255, 255, 255, 14 * (4 - i)), (2 + i * 3) * s, Qt::SolidLine,
                          Qt::RoundCap, Qt::RoundJoin));
            p.drawPath(path);
        }
    }
    p.setBrush(brush);
    p.setPen(QPen(Theme::Window, std::clamp(2.0 * s, 1.2, 3.0)));
    p.drawPath(path);
    if (lit && (seg.kind == ScanNodeKind::FreeSpace || seg.kind == ScanNodeKind::Inaccessible)) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, 40));
        p.drawPath(path);
    }
}

SunburstWidget::Label SunburstWidget::makeLabel(const ArcSegment& seg, QPointF c, double s, qreal dpr) const {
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
    const double room = seg.sweepAngle * midR - 2 * (CornerRadius + 4) * s;
    if (room < fm.horizontalAdvance(QStringLiteral("MMM"))) return {};

    QString text = seg.name;
    if (fm.horizontalAdvance(text) > room) {
        text = fm.elidedText(text, Qt::ElideRight, room);
        // Two characters and an ellipsis say nothing; leave the block blank.
        if (text.size() < 4) return {};
    }
    const QStringList chars = graphemes(text);
    if (chars.isEmpty()) return {};

    // Bottom half reads left to right too: run the text counter-clockwise.
    const double mid = seg.startAngle + seg.sweepAngle / 2.0;
    const bool flipped = mid > Pi / 2.0 && mid < 3 * Pi / 2.0;
    const double dir = flipped ? -1.0 : 1.0;
    const double total = fm.horizontalAdvance(text);
    double a = mid - dir * total / midR / 2.0;

    // Glyph outlines, filled with antialiasing: rotated drawText snaps glyphs
    // to the pixel grid and looks jagged.
    const double baseline = (fm.ascent() - fm.descent()) / 2.0;
    QPainterPath textPath;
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
    // Room for the strokes below, and the shadow under them.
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

    // White text with a soft drop shadow and a thin dark outline, so it reads
    // on bright and dark blocks alike.
    const bool free = seg.kind == ScanNodeKind::FreeSpace;
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(0, 0, 0, 40), 2.2 * fs, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPath(textPath.translated(0, 0.9 * fs));
    // A faint halo: a wide, very light stroke under a narrower, slightly darker one.
    p.setPen(QPen(QColor(0x05, 0x07, 0x0B, free ? 18 : 28), 2.6 * fs, Qt::SolidLine,
                  Qt::RoundCap, Qt::RoundJoin));
    p.drawPath(textPath);
    p.setPen(QPen(QColor(0x05, 0x07, 0x0B, free ? 30 : 45), 1.3 * fs, Qt::SolidLine,
                  Qt::RoundCap, Qt::RoundJoin));
    p.drawPath(textPath);
    p.setPen(Qt::NoPen);
    p.fillPath(textPath, free ? Theme::TextSoft : QColor(255, 255, 255));
    return label;
}

void SunburstWidget::blit(QPainter& p, QPoint at, const QImage& image, qreal dpr) const {
    // In device pixels, the image lands on whole pixels and is copied, not resampled.
    const QTransform logical = p.worldTransform();
    p.setWorldTransform(QTransform::fromScale(1 / dpr, 1 / dpr));
    p.drawImage(at, image);
    p.setWorldTransform(logical);
}

void SunburstWidget::paintTicks(QPainter& p, QPointF c, double s) const {
    const QPen minor(QColor(0x22, 0x2A, 0x38), 1.0);
    const QPen major(QColor(0x3A, 0x44, 0x58), 1.5);
    for (int i = 0; i < 120; ++i) {
        const double a = i / 120.0 * 2 * Pi;
        const bool isMajor = i % 10 == 0;
        p.setPen(isMajor ? major : minor);
        p.drawLine(polar(c, 287 * s, a), polar(c, (isMajor ? 298 : 293) * s, a));
    }
}

void SunburstWidget::paintCenterDisc(QPainter& p, QPointF c, double s) const {
    const double R = CenterRadius * s;
    QRadialGradient g(QPointF(c.x(), c.y() - 0.2 * R), 1.09 * R);
    g.setColorAt(0, QColor(0x15, 0x1A, 0x25));
    g.setColorAt(1, QColor(0x0D, 0x11, 0x18));
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawEllipse(c, R, R);
    p.save();
    p.setOpacity(0.16);
    paintDiscoBall(p, c, s, m_discoTime);
    p.restore();
    p.setPen(QPen(QColor(0x1E, 0x25, 0x33), 1));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(c, R - 0.5, R - 0.5);
}

void SunburstWidget::paintCenterText(QPainter& p, QPointF c, double s) const {
    const double R = CenterRadius * s;
    if (m_segments.isEmpty()) return;
    auto& str = Strings::instance();
    const ArcSegment& root = m_segments[0];
    const ArcSegment* hov = hoveredSegment();
    const bool atTop = m_tree && m_rootIdx == m_tree->root();

    QString label, big, sub;
    if (hov && hov->depth > 0) {
        const qint64 rv = value(root);
        const double pct = rv > 0 ? 100.0 * value(*hov) / rv : 0.0;
        label = hov->name;
        big = formatSize(value(*hov));
        sub = str.t("center.percent_of", {{"pct", QString::number(pct, 'f', 1)},
                                          {"name", atTop && !m_rootLabel.isEmpty() ? m_rootLabel : root.name}});
    } else if (atTop) {
        label = m_rootLabel.isEmpty() ? root.name : m_rootLabel;
        big = formatSize(value(root));
        // Free space sits under the root, or under each drive of a multi-drive scan.
        qint64 freeBytes = -1;
        auto addFree = [&](NodeIndex parent) {
            for (NodeIndex ch = m_tree->firstChild(parent); ch != NoNode; ch = m_tree->nextSibling(ch))
                if (m_tree->kind(ch) == ScanNodeKind::FreeSpace)
                    freeBytes = std::max<qint64>(freeBytes, 0) + nodeValue(*m_tree, ch, m_mode);
        };
        addFree(m_rootIdx);
        if (m_tree->hasVirtualRoot())
            for (NodeIndex d = m_tree->firstChild(m_rootIdx); d != NoNode; d = m_tree->nextSibling(d))
                addFree(d);
        if (freeBytes >= 0)
            sub = str.t("center.used_free", {{"used", formatSize(value(root) - freeBytes)},
                                             {"free", formatSize(freeBytes)}});
        else
            sub = str.t("center.items", {{"count", QString::number(m_tree->childCount(m_rootIdx))}});
    } else {
        label = root.name;
        big = formatSize(value(root));
        sub = str.t("center.items_up", {{"count", QString::number(m_tree->childCount(m_rootIdx))}});
    }

    const double fs = std::clamp(s, 0.7, 1.5);
    QFont fLabel = Theme::font(std::max(9, int(std::lround(12 * fs))));
    QFont fBig = Theme::font(std::max(18, int(std::lround(32 * fs))), QFont::Bold);
    fBig.setLetterSpacing(QFont::PercentageSpacing, 97);
    QFont fSub = fLabel;
    const QFontMetricsF mL(fLabel), mB(fBig), mS(fSub);

    const double gap = 2 * fs;
    const double h = mL.height() + mB.height() + mS.height() + 2 * gap;
    double y = c.y() - h / 2.0;
    const double wLabel = 160 * s, wSub = 170 * s;

    p.setFont(fLabel);
    p.setPen(Theme::TextMuted);
    p.drawText(QRectF(c.x() - wLabel / 2, y, wLabel, mL.height()), Qt::AlignCenter,
               mL.elidedText(label, Qt::ElideMiddle, wLabel));
    y += mL.height() + gap;
    p.setFont(fBig);
    p.setPen(Theme::TextStrong);
    p.drawText(QRectF(c.x() - R, y, 2 * R, mB.height()), Qt::AlignCenter, big);
    y += mB.height() + gap;
    p.setFont(fSub);
    p.setPen(Theme::TextFaint);
    p.drawText(QRectF(c.x() - wSub / 2, y, wSub, mS.height()), Qt::AlignCenter,
               mS.elidedText(sub, Qt::ElideRight, wSub));
}

void SunburstWidget::setDiscoTime(double seconds) {
    m_discoTime = seconds;
    m_centerDisc = QImage();
    update();
}

void SunburstWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QPointF c = chartCenter();
    const double s = scale();
    if (s <= 0) return;

    paintTicks(p, c, s);

    const qreal dpr = devicePixelRatioF();
    const QSize native(static_cast<int>(width() * dpr), static_cast<int>(height() * dpr));
    if (!m_cacheValid || m_cache.size() != native) {
        m_cache = QPixmap(native);
        m_cache.setDevicePixelRatio(dpr);
        m_cache.fill(Qt::transparent);
        QPainter cp(&m_cache);
        cp.setRenderHint(QPainter::Antialiasing);
        for (int i = 1; i < m_segments.size(); ++i)
            paintSegment(cp, m_segments[i], c, s, false);
        m_labels.clear();
        if (m_showLabels) {
            m_labels.resize(m_segments.size());
            for (int i = 1; i < m_segments.size(); ++i) {
                m_labels[i] = makeLabel(m_segments[i], c, s, dpr);
                if (!m_labels[i].image.isNull()) blit(cp, m_labels[i].at, m_labels[i].image, dpr);
            }
        }
        m_centerDisc = QImage();
        m_cacheValid = true;
    }
    if (m_centerDisc.isNull()) {
        const double r = 114 * s + 1;   // the ball's glow reaches a little past the disc
        const QRect device = QRectF((c.x() - r) * dpr, (c.y() - r) * dpr, 2 * r * dpr, 2 * r * dpr)
                                 .toAlignedRect();
        m_centerDisc = QImage(device.size(), QImage::Format_ARGB32_Premultiplied);
        m_centerDisc.fill(Qt::transparent);
        QPainter q(&m_centerDisc);
        q.setRenderHint(QPainter::Antialiasing);
        q.translate(-QPointF(device.topLeft()));
        q.scale(dpr, dpr);
        paintCenterDisc(q, c, s);
        m_centerDiscAt = device.topLeft();
    }

    const int hov = m_menuIndex >= 0 ? m_menuIndex : m_hoveredIndex;
    if (hov > 0) {
        // Everything else fades back; the hovered item, its parents and its
        // contents stay at full strength.
        p.setOpacity(0.3);
        p.drawPixmap(0, 0, m_cache);
        p.setOpacity(1.0);
        for (int i = 1; i < m_segments.size(); ++i)
            if (i != hov && isRelated(i, hov))
                paintSegment(p, m_segments[i], c, s, false);
        paintSegment(p, m_segments[hov], c, s, true);
        for (int i = 1; i < m_labels.size(); ++i)
            if (!m_labels[i].image.isNull() && isRelated(i, hov))
                blit(p, m_labels[i].at, m_labels[i].image, dpr);
    } else {
        p.drawPixmap(0, 0, m_cache);
    }

    blit(p, m_centerDiscAt, m_centerDisc, dpr);
    paintCenterText(p, c, s);
}

// --- Input ---

void SunburstWidget::setHovered(int index) {
    if (index == m_hoveredIndex) return;
    m_hoveredIndex = index;
    const ArcSegment* seg = segment(index);
    const bool clickable = seg && (seg->depth == 0 ? m_tree && m_rootIdx != m_tree->root()
                                                   : (seg->canOpen || seg->isSmallGroup));
    setCursor(clickable ? Qt::PointingHandCursor : Qt::ArrowCursor);
    update();
    emit hoverChanged();
}

void SunburstWidget::mouseMoveEvent(QMouseEvent* event) {
    if (m_menuIndex >= 0) return;
    setHovered(hitTest(event->position()));
}

void SunburstWidget::mousePressEvent(QMouseEvent* event) {
    if (event->button() != Qt::LeftButton) return;
    const int idx = hitTest(event->position());
    if (idx < 0) return;
    const ArcSegment& seg = m_segments[idx];
    if (seg.depth == 0) {
        emit navigateUp();
    } else if (seg.isSmallGroup) {
        emit toggleSmallGroup(seg.smallGroupParent);
    } else if (seg.canOpen) {
        emit navigateInto(seg.nodeIndex);
    } else if (seg.nodeIndex != NoNode) {
        emit selectNode(seg.nodeIndex);
    }
}

void SunburstWidget::contextMenuEvent(QContextMenuEvent* event) {
    const int idx = hitTest(event->pos());
    if (idx <= 0) return;
    const ArcSegment& seg = m_segments[idx];
    if (seg.isSmallGroup || isSpecial(seg.kind) || seg.nodeIndex == NoNode) return;
    m_hoveredIndex = idx;
    setMenuSegment(idx);
    emit contextMenuRequested(idx, event->globalPos());
}

void SunburstWidget::leaveEvent(QEvent*) {
    if (m_menuIndex >= 0) return;
    setHovered(-1);
}

void SunburstWidget::resizeEvent(QResizeEvent*) {
    m_cacheValid = false;
}
