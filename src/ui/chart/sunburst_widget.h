#pragma once

#include "core/app_types.h"
#include "core/file_types.h"
#include "core/scan_tree.h"
#include "ui/chart/sunburst_layout.h"
#include "ui/chart/sunburst_painting.h"
#include <QImage>
#include <QPixmap>
#include <QSet>
#include <QVector>
#include <QWidget>

// Sunburst of the current folder: four rings around a center disc, colored by
// kind (folders) and file type, as in the design. Clicking a folder opens it,
// the center goes up, right-click asks for the item menu. SunburstLayout
// places the segments; this draws them and handles the pointer.
class SunburstWidget : public QWidget {
    Q_OBJECT

public:
    explicit SunburstWidget(QWidget* parent = nullptr);

    void setData(ScanTree* tree, NodeIndex root, const QSet<NodeIndex>& expandedSmallGroups, SizeMode mode);
    // Name shown in the center at the top level ("Local Disk (C:)").
    void setRootLabel(const QString& label);
    // Names on the blocks (off by default).
    void setShowLabels(bool on);
    void setDiscoTime(double seconds);

    const ArcSegment* hoveredSegment() const;
    const ArcSegment* segment(int index) const { return m_layout.segment(index); }
    QVector<ColorKey> legendKeys() const { return m_layout.legendKeys(); }
    qint64 value(const ArcSegment& seg) const { return m_layout.value(seg); }

    // Keep a segment lit while its context menu is open; -1 releases it.
    void setMenuSegment(int index);

    QSize sizeHint() const override { return {600, 600}; }
    QSize minimumSizeHint() const override { return {240, 240}; }

signals:
    void navigateInto(NodeIndex idx);
    // The center disc: one level up.
    void navigateUp();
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
    int hitTest(const QPointF& pos) const;
    void setHovered(int index);

    double scale() const;
    QPointF chartCenter() const;
    // Redraws the images below when they are out of date.
    void updateCache(QPointF c, double s, qreal dpr);
    void updateCenterDisc(QPointF c, double s, qreal dpr);
    // The hovered item, its parents and its contents at full strength, the rest faded.
    void paintHovered(QPainter& p, int hovered, QPointF c, double s, qreal dpr) const;
    void paintCenterText(QPainter& p, QPointF c, double s) const;
    // The center's three lines: what it shows, its size, and a note under it.
    void centerTexts(QString& label, QString& big, QString& sub) const;
    // Free space under the root, or under each drive of a multi-drive scan; -1 if none.
    qint64 freeBytes() const;

    ScanTree* m_tree = nullptr;
    NodeIndex m_rootIdx = NoNode;
    qint64 m_rootSize = -1;
    qint64 m_rootLogicalSize = -1;
    SizeMode m_mode = SizeMode::OnDisk;
    QSet<NodeIndex> m_expandedSmallGroups;
    QString m_rootLabel;
    bool m_showLabels = false;
    double m_discoTime = 0;

    SunburstLayout m_layout;
    int m_hoveredIndex = -1;
    int m_menuIndex = -1;

    // Kept as images, so hovering only redraws the lit blocks: all segments
    // at full strength with their names, each name on its own (indexed like
    // the segments; empty with names off), and the center disc's backdrop.
    QPixmap m_cache;
    bool m_cacheValid = false;
    QVector<SunburstPainting::Label> m_labels;
    QImage m_centerDisc;
    QPoint m_centerDiscAt;
};
