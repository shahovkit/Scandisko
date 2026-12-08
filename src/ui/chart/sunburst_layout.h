#pragma once

#include "core/app_types.h"
#include "core/file_types.h"
#include "core/scan_tree.h"
#include <QColor>
#include <QPointF>
#include <QSet>
#include <QString>
#include <QVector>

struct ArcSegment {
    double startAngle = 0;   // radians, 0 = 12 o'clock, clockwise
    double sweepAngle = 0;
    int depth = 0;   // 0 = the center disc (current folder)
    QString name;
    NodeIndex nodeIndex = NoNode;
    ScanNodeKind kind = ScanNodeKind::File;
    qint64 size = 0;          // on disk
    qint64 logicalSize = 0;   // real size
    ColorKey key = ColorKey::Other;
    QColor color;   // base color (before the sheen)
    bool isSmallGroup = false;
    NodeIndex smallGroupParent = NoNode;
    int parentSeg = -1;
    bool canOpen = false;   // a folder with contents
};

// The sunburst's segments for one folder, without drawing them: the center
// disc (segment 0), then a block on the rings for each item down to four
// levels, sized by its share of its parent, and the kinds the legend shows.
// Items too small to see are grouped into one block per folder, unless that
// folder's group is expanded.
class SunburstLayout {
public:
    void build(const ScanTree* tree, NodeIndex root, const QSet<NodeIndex>& expandedSmallGroups,
               SizeMode mode);

    const QVector<ArcSegment>& segments() const { return m_segments; }
    const ArcSegment* segment(int index) const;
    // The kinds present on the rings, in legend order.
    const QVector<ColorKey>& legendKeys() const { return m_legendKeys; }
    // A segment's size in the current size mode.
    qint64 value(const ArcSegment& seg) const;

    // The segment at `pos` on a chart centered on `center` at `scale` (view
    // box units to pixels): 0 for the center disc, -1 for none.
    int hitTest(QPointF pos, QPointF center, double scale) const;
    // Whether segment `index` is `hovered` itself, one of its ancestors or
    // one of its descendants.
    bool isRelated(int index, int hovered) const;

private:
    void addChildren(NodeIndex idx, int parentSeg, int depth, double a0, double sweep, qint64 referenceSize);
    void addSmallGroup(const SmallGroupInfo& group, NodeIndex parent, int parentSeg, int depth, double a0,
                       double sweep);

    const ScanTree* m_tree = nullptr;
    SizeMode m_mode = SizeMode::OnDisk;
    QSet<NodeIndex> m_expandedSmallGroups;
    QVector<ArcSegment> m_segments;
    QVector<ColorKey> m_legendKeys;
};
