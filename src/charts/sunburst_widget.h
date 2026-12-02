#pragma once

#include <QWidget>
#include <QPixmap>
#include <QPainterPath>
#include <QVector>
#include <QSet>
#include "chart_colors.h"
#include "models/app_types.h"
#include "models/scan_tree.h"

struct ArcSegment {
    double startAngle = 0;    // radians, 0 = 12 o'clock, clockwise
    double sweepAngle = 0;
    int depth = 0;            // 0 = the center disc (current folder)
    QString name;
    NodeIndex nodeIndex = NoNode;
    ScanNodeKind kind = ScanNodeKind::File;
    qint64 size = 0;          // on disk
    qint64 logicalSize = 0;   // real size
    ColorKey key = ColorKey::Other;
    QColor color;             // base color (before the sheen)
    bool isSmallGroup = false;
    NodeIndex smallGroupParent = NoNode;
    int parentSeg = -1;
    bool canOpen = false;     // a folder with contents
};

// Sunburst of the current folder: four rings around a center disc, colored by
// kind (folders) and file type, as in the design. Clicking a folder opens it,
// the center goes up, right-click asks for the item menu.
class SunburstWidget : public QWidget {
    Q_OBJECT

public:
    explicit SunburstWidget(QWidget* parent = nullptr);

    void setData(ScanTree* tree, NodeIndex root, const QSet<NodeIndex>& expandedSmallGroups,
                 SizeMode mode);
    // Name shown in the center at the top level ("Local Disk (C:)").
    void setRootLabel(const QString& label);
    // Names on the blocks (off by default).
    void setShowLabels(bool on);

    const ArcSegment* hoveredSegment() const;
    const ArcSegment* segment(int index) const;
    QVector<ColorKey> legendKeys() const { return m_legendKeys; }
    qint64 value(const ArcSegment& seg) const;

    // Keep a segment lit while its context menu is open; -1 releases it.
    void setMenuSegment(int index);

    QSize sizeHint() const override { return {600, 600}; }
    QSize minimumSizeHint() const override { return {240, 240}; }

signals:
    void navigateInto(NodeIndex idx);
    void navigateUp();
    void selectNode(NodeIndex idx);
    void toggleSmallGroup(NodeIndex parentIdx);
    void hoverChanged();
    void legendChanged();
    void contextMenuRequested(int segmentIndex, const QPoint& globalPos);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    void buildSegments();
    void addChildren(NodeIndex idx, int parentSeg, int depth, double a0, double sweep,
                     qint64 referenceSize);
    int hitTest(const QPointF& pos) const;
    void setHovered(int index);

    double scale() const;
    QPointF chartCenter() const;
    QPainterPath segmentPath(const ArcSegment& seg, QPointF c, double s) const;
    void paintSegment(QPainter& p, const ArcSegment& seg, QPointF c, double s, bool lit) const;
    void paintLabel(QPainter& p, const ArcSegment& seg, QPointF c, double s) const;
    void paintTicks(QPainter& p, QPointF c, double s) const;
    void paintCenter(QPainter& p, QPointF c, double s) const;
    bool isRelated(int index, int hovered) const;

    ScanTree* m_tree = nullptr;
    NodeIndex m_rootIdx = NoNode;
    qint64 m_rootSize = -1;
    qint64 m_rootLogicalSize = -1;
    SizeMode m_mode = SizeMode::OnDisk;
    QSet<NodeIndex> m_expandedSmallGroups;
    QString m_rootLabel;
    bool m_showLabels = false;

    QVector<ArcSegment> m_segments;
    QVector<ColorKey> m_legendKeys;
    int m_hoveredIndex = -1;
    int m_menuIndex = -1;

    QPixmap m_cache;   // all segments at full strength
    bool m_cacheValid = false;
};
