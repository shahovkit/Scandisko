#include "ui/chart/sunburst_layout.h"
#include "core/app_types.h"
#include "core/file_types.h"
#include "core/scan_tree.h"
#include "i18n/strings.h"
#include "ui/chart/ring_geometry.h"
#include "ui/style/palette.h"
#include "ui/style/theme.h"
#include <QColor>
#include <QPointF>
#include <QString>
#include <algorithm>
#include <cmath>
#include <utility>

using RingGeometry::Pi;
using RingGeometry::RingCount;
using RingGeometry::Rings;

namespace {

// A block smaller than this share of the folder joins its small-items group.
constexpr double SmallItemThreshold = 0.003;

QColor folderColor(int depth, int siblingIndex) {
    const QColor white(Qt::white);
    QColor c = keyColor(ColorKey::Folder);
    if (depth == 1)
        c = Theme::blend(c, Theme::Window, 0.22);
    else if (depth == 3)
        c = Theme::blend(c, white, 0.12);
    else if (depth >= 4)
        c = Theme::blend(c, white, 0.22);
    if (siblingIndex % 2 == 1) c = Theme::blend(c, Theme::Window, 0.16);
    return c;
}

bool isSpecial(ScanNodeKind k) {
    return k == ScanNodeKind::FreeSpace || k == ScanNodeKind::Inaccessible;
}

} // namespace

void SunburstLayout::build(const ScanTree* tree, NodeIndex root, const QSet<NodeIndex>& expandedSmallGroups) {
    m_tree = tree;
    m_expandedSmallGroups = expandedSmallGroups;
    m_segments.clear();
    m_legendKeys.clear();
    if (!m_tree || root == NoNode) return;

    const QString rootName = m_tree->name(root);
    const ScanNodeKind rootKind = m_tree->kind(root);
    ArcSegment center;
    center.startAngle = 0;
    center.sweepAngle = 2 * Pi;
    center.depth = 0;
    center.name = rootName;
    center.nodeIndex = root;
    center.kind = rootKind;
    center.size = m_tree->size(root);
    center.key = colorKey(rootKind, rootName);
    center.color = keyColor(center.key);
    m_segments.append(center);

    const qint64 rootValue = m_tree->size(root);
    if (rootValue > 0) addChildren(root, 0, 1, 0.0, 2 * Pi, rootValue);

    bool seen[static_cast<int>(ColorKey::Count)] = {};
    for (int i = 1; i < m_segments.size(); ++i) seen[static_cast<int>(m_segments[i].key)] = true;
    for (int k = 0; k < static_cast<int>(ColorKey::Count); ++k)
        if (seen[k]) m_legendKeys.append(static_cast<ColorKey>(k));
}

void SunburstLayout::addChildren(NodeIndex idx, int parentSeg, int depth, double a0, double sweep,
                                 qint64 referenceSize) {
    if (depth > RingCount || m_tree->childCount(idx) == 0) return;

    const double threshold = m_expandedSmallGroups.contains(idx) ? 0.0 : SmallItemThreshold;
    GroupResult grouped = groupSmallItems(*m_tree, idx, referenceSize, threshold);

    // Free space and [Inaccessible] lead, the rest goes largest first.
    std::sort(grouped.significant.begin(), grouped.significant.end(), [this](NodeIndex a, NodeIndex b) {
        const bool sa = isSpecial(m_tree->kind(a)), sb = isSpecial(m_tree->kind(b));
        if (sa != sb) return sa;
        return m_tree->size(a) > m_tree->size(b);
    });

    // Share out the larger of the children's sum and the folder's own size (a
    // drive root is its capacity, so its files leave the rest of it empty).
    const qint64 groupValue = grouped.hasSmallGroup ? grouped.smallGroup.size : 0;
    qint64 total = groupValue;
    for (NodeIndex c : std::as_const(grouped.significant)) total += std::max<qint64>(0, m_tree->size(c));
    const double denom = static_cast<double>(std::max<qint64>(total, m_tree->size(idx)));
    if (denom <= 0) return;

    double a = a0;
    int folderIndex = 0;
    for (NodeIndex c : std::as_const(grouped.significant)) {
        const qint64 v = m_tree->size(c);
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
        seg.key = colorKey(seg.kind, seg.name);
        seg.color = seg.key == ColorKey::Folder ? folderColor(depth, folderIndex++) : keyColor(seg.key);
        seg.parentSeg = parentSeg;
        seg.canOpen = seg.kind == ScanNodeKind::Directory && m_tree->childCount(c) > 0;
        m_segments.append(seg);
        const int segIndex = static_cast<int>(m_segments.size()) - 1;

        if (seg.kind == ScanNodeKind::Directory) addChildren(c, segIndex, depth + 1, a, sw, referenceSize);
        a += sw;
    }

    if (groupValue > 0)
        addSmallGroup(grouped.smallGroup, idx, parentSeg, depth, a, groupValue / denom * sweep);
}

void SunburstLayout::addSmallGroup(const SmallGroupInfo& group, NodeIndex parent, int parentSeg, int depth,
                                   double a0, double sweep) {
    ArcSegment seg;
    seg.startAngle = a0;
    seg.sweepAngle = sweep;
    seg.depth = depth;
    seg.name = Strings::instance().t("chart.small_items", {{"count", QString::number(group.count)}});
    seg.kind = ScanNodeKind::File;
    seg.size = group.size;
    seg.key = ColorKey::Other;
    seg.color = keyColor(ColorKey::Other);
    seg.isSmallGroup = true;
    seg.smallGroupParent = parent;
    seg.parentSeg = parentSeg;
    m_segments.append(seg);
}

const ArcSegment* SunburstLayout::segment(int index) const {
    return (index >= 0 && index < m_segments.size()) ? &m_segments[index] : nullptr;
}

int SunburstLayout::hitTest(QPointF pos, QPointF center, double scale) const {
    if (m_segments.isEmpty() || scale <= 0) return -1;
    const double dx = pos.x() - center.x(), dy = pos.y() - center.y();
    const double r = std::hypot(dx, dy) / scale;
    if (r <= RingGeometry::CenterRadius) return 0;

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
        if (seg.depth == depth && a >= seg.startAngle && a < seg.startAngle + seg.sweepAngle) return i;
    }
    return -1;
}

bool SunburstLayout::isRelated(int index, int hovered) const {
    if (index == hovered) return true;
    // Ancestor of the hovered segment?
    for (int p = m_segments[hovered].parentSeg; p > 0; p = m_segments[p].parentSeg)
        if (p == index) return true;
    // Descendant of it?
    for (int p = m_segments[index].parentSeg; p > 0; p = m_segments[p].parentSeg)
        if (p == hovered) return true;
    return false;
}
