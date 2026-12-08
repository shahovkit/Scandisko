#pragma once

#include "platform/system_info.h"
#include <QAbstractButton>
#include <QColor>
#include <QRectF>
#include <QSize>

class QPainter;

// One volume: icon, name, usage ring, usage bar, free space.
class DriveCard : public QAbstractButton {
    Q_OBJECT
public:
    explicit DriveCard(const SystemInfo::Volume& volume, QWidget* parent = nullptr);
    const SystemInfo::Volume& volume() const { return m_volume; }
    void setSelected(bool on);
    QSize sizeHint() const override { return {300, 114}; }
    QSize minimumSizeHint() const override { return {220, 114}; }

signals:
    void activated();   // Enter: scan this drive alone

protected:
    void paintEvent(QPaintEvent*) override;
    void enterEvent(QEnterEvent*) override;
    void leaveEvent(QEvent*) override;
    void keyPressEvent(QKeyEvent*) override;

private:
    // The card itself, with a glow when picked.
    void paintCard(QPainter& p) const;
    // The drive icon's tile, with the pick mark on its corner.
    void paintTile(QPainter& p, const QRectF& tile) const;
    void paintUsageRing(QPainter& p, const QRectF& ring, int percent, const QColor& color) const;
    // Name and file system beside the tile.
    void paintName(QPainter& p, double x, double top, double width) const;
    void paintUsageBar(QPainter& p, const QRectF& bar, int percent, const QColor& color) const;
    // "493 GB free of 931 GB", and "Almost full" on the right.
    void paintFreeRow(QPainter& p, const QRectF& row, bool almostFull) const;

    SystemInfo::Volume m_volume;
    bool m_selected = false;
    bool m_hover = false;
};
