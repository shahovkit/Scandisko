#pragma once

#include "core/scan_tree.h"
#include <QRectF>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QWidget>

// Clickable path of the current folder; drops leading parts when narrow.
class BreadcrumbBar : public QWidget {
    Q_OBJECT
public:
    explicit BreadcrumbBar(QWidget* parent = nullptr);
    void setCrumbs(const QStringList& names, const QVector<NodeIndex>& nodes);
    QSize sizeHint() const override { return {200, 28}; }
    QSize minimumSizeHint() const override { return {40, 28}; }

signals:
    void crumbClicked(NodeIndex node);

protected:
    void paintEvent(QPaintEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void leaveEvent(QEvent*) override;

private:
    struct Item {
        QString text;
        NodeIndex node;
        QRectF rect;
        bool isLast;
        bool chevronBefore;
    };
    QVector<Item> layoutItems() const;

    QStringList m_names;
    QVector<NodeIndex> m_nodes;
    int m_hover = -1;
};
