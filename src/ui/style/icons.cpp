#include "ui/style/icons.h"
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <initializer_list>

namespace {

QPainterPath roundedCornerPath(std::initializer_list<QPointF> pts) {
    QPainterPath path;
    auto it = pts.begin();
    path.moveTo(*it++);
    for (; it != pts.end(); ++it) path.lineTo(*it);
    return path;
}

QPainterPath shieldPath() {
    QPainterPath s;
    s.moveTo(12, 3);
    s.lineTo(4, 6);
    s.lineTo(4, 12);
    s.cubicTo(4, 17, 7.5, 20, 12, 21);
    s.cubicTo(16.5, 20, 20, 17, 20, 12);
    s.lineTo(20, 6);
    s.closeSubpath();
    return s;
}

void paintLogo(QPainter& p) {
    const QPixmap mark(QStringLiteral(":/disco-mark.png"));
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawPixmap(QRectF(0, 0, 24, 24), mark, mark.rect());
}

void paintSettings(QPainter& p) {
    p.drawLine(QPointF(4, 7), QPointF(14, 7));
    p.drawLine(QPointF(18, 7), QPointF(20, 7));
    p.drawLine(QPointF(4, 17), QPointF(8, 17));
    p.drawLine(QPointF(12, 17), QPointF(20, 17));
    p.drawEllipse(QPointF(16, 7), 2, 2);
    p.drawEllipse(QPointF(10, 17), 2, 2);
}

void paintRescan(QPainter& p) {
    QPainterPath a;
    a.arcMoveTo(QRectF(3, 3, 18, 18), 0);
    a.arcTo(QRectF(3, 3, 18, 18), 0, -315);
    p.drawPath(a);
    p.drawPath(roundedCornerPath({{21, 3}, {21, 9}, {15, 9}}));
}

void paintDrive(QPainter& p) {
    p.drawRoundedRect(QRectF(3, 13, 18, 7), 2, 2);
    p.drawPath(roundedCornerPath({{5, 13}, {7.5, 5}, {16.5, 5}, {19, 13}}));
    p.drawPoint(QPointF(7, 16.5));
    p.drawPoint(QPointF(10.5, 16.5));
}

void paintFolder(QPainter& p) {
    QPainterPath f;
    f.moveTo(3, 7);
    f.quadTo(3, 5, 5, 5);
    f.lineTo(9, 5);
    f.lineTo(11, 7);
    f.lineTo(19, 7);
    f.quadTo(21, 7, 21, 9);
    f.lineTo(21, 17);
    f.quadTo(21, 19, 19, 19);
    f.lineTo(5, 19);
    f.quadTo(3, 19, 3, 17);
    f.closeSubpath();
    p.drawPath(f);
}

void paintExternal(QPainter& p) {
    p.drawPath(roundedCornerPath({{14, 3}, {21, 3}, {21, 10}}));
    p.drawLine(QPointF(10, 14), QPointF(21, 3));
    QPainterPath b;
    b.moveTo(19, 14);
    b.lineTo(19, 19);
    b.quadTo(19, 21, 17, 21);
    b.lineTo(5, 21);
    b.quadTo(3, 21, 3, 19);
    b.lineTo(3, 7);
    b.quadTo(3, 5, 5, 5);
    b.lineTo(10, 5);
    p.drawPath(b);
}

void paintCopy(QPainter& p) {
    p.drawRoundedRect(QRectF(9, 9, 12, 12), 2, 2);
    QPainterPath b;
    b.moveTo(5, 15);
    b.lineTo(5, 5);
    b.quadTo(5, 3, 7, 3);
    b.lineTo(17, 3);
    p.drawPath(b);
}

// A trash can; `crossed`: with a cross on it, gone for good.
void paintTrash(QPainter& p, bool crossed) {
    p.drawLine(QPointF(3, 6), QPointF(21, 6));
    p.drawPath(roundedCornerPath({{8, 6}, {8, 4}, {16, 4}, {16, 6}}));
    p.drawPath(roundedCornerPath({{6, 6}, {7, 20}, {17, 20}, {18, 6}}));
    if (!crossed) return;
    p.drawLine(QPointF(9.8, 10.3), QPointF(14.2, 15.7));
    p.drawLine(QPointF(14.2, 10.3), QPointF(9.8, 15.7));
}

// `icon` on the 24x24 grid, with the pen already set.
void paintShape(QPainter& p, Icon icon) {
    switch (icon) {
    case Icon::Logo: paintLogo(p); break;
    case Icon::Settings: paintSettings(p); break;
    case Icon::Back: p.drawPath(roundedCornerPath({{15, 18}, {9, 12}, {15, 6}})); break;
    case Icon::ChevronRight: p.drawPath(roundedCornerPath({{9, 6}, {15, 12}, {9, 18}})); break;
    case Icon::Home:
        p.drawPath(roundedCornerPath({{3, 10.5}, {12, 3}, {21, 10.5}}));
        p.drawPath(roundedCornerPath({{5, 9}, {5, 21}, {19, 21}, {19, 9}}));
        break;
    case Icon::Rescan: paintRescan(p); break;
    case Icon::Plus:
        p.drawLine(QPointF(12, 5), QPointF(12, 19));
        p.drawLine(QPointF(5, 12), QPointF(19, 12));
        break;
    case Icon::Drive: paintDrive(p); break;
    case Icon::Folder: paintFolder(p); break;
    case Icon::Search:
        p.drawEllipse(QPointF(11, 11), 7, 7);
        p.drawLine(QPointF(20, 20), QPointF(16, 16));
        break;
    case Icon::Shield: p.drawPath(shieldPath()); break;
    case Icon::ShieldAlert:
        p.drawPath(shieldPath());
        p.drawLine(QPointF(12, 8), QPointF(12, 13));
        p.drawPoint(QPointF(12, 16));
        break;
    case Icon::External: paintExternal(p); break;
    case Icon::Copy: paintCopy(p); break;
    case Icon::Trash: paintTrash(p, false); break;
    case Icon::TrashX: paintTrash(p, true); break;
    }
}

} // namespace

namespace Icons {

void paint(QPainter& p, Icon icon, const QRectF& rect, const QColor& color, double stroke) {
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(rect.topLeft());
    p.scale(rect.width() / 24.0, rect.height() / 24.0);
    p.setPen(QPen(color, stroke, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    paintShape(p, icon);
    p.restore();
}

QIcon make(Icon icon, const QColor& color, int size, double stroke) {
    QIcon result;
    for (int scale : {1, 2}) {
        QPixmap pm(size * scale, size * scale);
        pm.setDevicePixelRatio(scale);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        paint(p, icon, QRectF(0, 0, size, size), color, stroke);
        p.end();
        result.addPixmap(pm);
    }
    return result;
}

} // namespace Icons
