#pragma once

#include <QWidget>
#include <QPixmap>
#include <QPainterPath>
#include <QElapsedTimer>
#include <QVector>
#include <QSet>
#include "models/app_types.h"
#include "models/scan_tree.h"

struct ArcSegment {
    double startAngle;
    double sweepAngle;
    int depth;
    QString name;
    NodeIndex nodeIndex = NoNode;
    ScanNodeKind kind;
    qint64 size;          // on disk; sets the arc's angle
    qint64 logicalSize;   // real size, shown in the tooltip when it differs
    QColor color;
    bool isSmallGroup = false;
    NodeIndex smallGroupParent = NoNode; // parent NodeIndex for small group toggle
};

class SunburstWidget : public QWidget {
    Q_OBJECT

public:
    explicit SunburstWidget(QWidget* parent = nullptr);

    void setData(ScanTree* tree, NodeIndex root, const QSet<NodeIndex>& expandedSmallGroups);

signals:
    void navigateInto(NodeIndex idx);
    void navigateUp();
    void selectNode(NodeIndex idx);
    void toggleSmallGroup(NodeIndex parentIdx);
    void hoverChanged(NodeIndex idx, const QString& size);
    void showInExplorer(NodeIndex idx);
    void copyPath(NodeIndex idx);
    void deleteRequested(NodeIndex idx);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void changeEvent(QEvent* event) override;

private:
    void buildSegments();
    void buildHitPaths();
    void invalidateCache();
    int hitTest(const QPointF& pos) const;

    double getInnerRadius(int depth, double maxRadius) const;
    double getOuterRadius(int depth, double maxRadius) const;

    QPainterPath buildArcPath(QPointF center, double innerR, double outerR,
                              double startAngle, double sweepAngle) const;
    void drawLabel(QPainter& painter, QPointF center, const ArcSegment& seg,
                   double innerR, double outerR, double maxRadius) const;
    void drawCenterLabel(QPainter& painter, QPointF center, const ArcSegment& seg,
                         double outerR) const;
    void paintBase(QPainter& painter, const QSize& size);

    ScanTree* m_tree = nullptr;
    NodeIndex m_rootIdx = NoNode;
    qint64 m_rootSize = -1;
    QSet<NodeIndex> m_expandedSmallGroups;

    QVector<ArcSegment> m_segments;
    QVector<QPainterPath> m_hitPaths;
    int m_hoveredIndex = -1;
    bool m_contextMenuOpen = false;

    QPixmap m_cachedPixmap;
    bool m_cacheValid = false;
    QSize m_lastSize;

    QElapsedTimer m_hoverTimer;

    // Tooltip
    QString m_tooltipText;
    QPointF m_tooltipPos;
};
