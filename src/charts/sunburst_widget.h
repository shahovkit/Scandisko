#pragma once

#include <QWidget>
#include <QPixmap>
#include <QPainterPath>
#include <QElapsedTimer>
#include <QVector>
#include <QSet>
#include "models/app_types.h"

struct ScanNode;

struct ArcSegment {
    double startAngle;
    double sweepAngle;
    int depth;
    QString name;
    QString path;
    ScanNodeKind kind;
    qint64 size;
    QColor color;
    bool isSmallGroup = false;
};

class SunburstWidget : public QWidget {
    Q_OBJECT

public:
    explicit SunburstWidget(QWidget* parent = nullptr);

    void setData(ScanNode* root, ColorMode colorMode, const QSet<QString>& expandedSmallGroups);

signals:
    void navigateInto(const QString& path);
    void navigateUp();
    void selectNode(const QString& path);
    void toggleSmallGroup(const QString& parentPath);
    void hoverChanged(const QString& path, const QString& size);
    void showInExplorer(const QString& path);
    void copyPath(const QString& path);
    void deleteRequested(const QString& path);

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

    ScanNode* m_root = nullptr;
    qint64 m_rootSize = -1;   // tracks tree mutations (e.g. delete) under the same root pointer
    ColorMode m_colorMode = ColorMode::Category;
    QSet<QString> m_expandedSmallGroups;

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
