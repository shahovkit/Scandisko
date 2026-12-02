#include "icons.h"
#include "theme.h"
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>

namespace {

QPainterPath roundedCornerPath(std::initializer_list<QPointF> pts) {
    QPainterPath path;
    auto it = pts.begin();
    path.moveTo(*it++);
    for (; it != pts.end(); ++it) path.lineTo(*it);
    return path;
}

} // namespace

namespace Icons {

void paint(QPainter& p, Icon icon, const QRectF& rect, const QColor& color, double stroke) {
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(rect.topLeft());
    p.scale(rect.width() / 24.0, rect.height() / 24.0);

    QPen pen(color, stroke, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);

    auto shield = []() {
        QPainterPath s;
        s.moveTo(12, 3);
        s.lineTo(4, 6);
        s.lineTo(4, 12);
        s.cubicTo(4, 17, 7.5, 20, 12, 21);
        s.cubicTo(16.5, 20, 20, 17, 20, 12);
        s.lineTo(20, 6);
        s.closeSubpath();
        return s;
    };

    switch (icon) {
    case Icon::Logo: {
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawEllipse(QPointF(12, 12), 2.6, 2.6);
        p.setBrush(Qt::NoBrush);
        QPen arc(color, 2.2, Qt::SolidLine, Qt::RoundCap);
        p.setPen(arc);
        QPainterPath inner;
        inner.arcMoveTo(QRectF(5.5, 5.5, 13, 13), 90);
        inner.arcTo(QRectF(5.5, 5.5, 13, 13), 90, -270);
        p.drawPath(inner);
        QColor faded = color;
        faded.setAlphaF(0.55);
        arc.setColor(faded);
        p.setPen(arc);
        QPainterPath outer;
        outer.arcMoveTo(QRectF(1.8, 1.8, 20.4, 20.4), 90);
        outer.arcTo(QRectF(1.8, 1.8, 20.4, 20.4), 90, -270);
        p.drawPath(outer);
        break;
    }
    case Icon::Settings:
        p.drawLine(QPointF(4, 7), QPointF(14, 7));
        p.drawLine(QPointF(18, 7), QPointF(20, 7));
        p.drawLine(QPointF(4, 17), QPointF(8, 17));
        p.drawLine(QPointF(12, 17), QPointF(20, 17));
        p.drawEllipse(QPointF(16, 7), 2, 2);
        p.drawEllipse(QPointF(10, 17), 2, 2);
        break;
    case Icon::Back:
        p.drawPath(roundedCornerPath({{15, 18}, {9, 12}, {15, 6}}));
        break;
    case Icon::ChevronRight:
        p.drawPath(roundedCornerPath({{9, 6}, {15, 12}, {9, 18}}));
        break;
    case Icon::Home:
        p.drawPath(roundedCornerPath({{3, 10.5}, {12, 3}, {21, 10.5}}));
        p.drawPath(roundedCornerPath({{5, 9}, {5, 21}, {19, 21}, {19, 9}}));
        break;
    case Icon::Rescan: {
        QPainterPath a;
        a.arcMoveTo(QRectF(3, 3, 18, 18), 0);
        a.arcTo(QRectF(3, 3, 18, 18), 0, -315);
        p.drawPath(a);
        p.drawPath(roundedCornerPath({{21, 3}, {21, 9}, {15, 9}}));
        break;
    }
    case Icon::Plus:
        p.drawLine(QPointF(12, 5), QPointF(12, 19));
        p.drawLine(QPointF(5, 12), QPointF(19, 12));
        break;
    case Icon::Drive: {
        p.drawRoundedRect(QRectF(3, 13, 18, 7), 2, 2);
        p.drawPath(roundedCornerPath({{5, 13}, {7.5, 5}, {16.5, 5}, {19, 13}}));
        p.drawPoint(QPointF(7, 16.5));
        p.drawPoint(QPointF(10.5, 16.5));
        break;
    }
    case Icon::Folder: {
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
        break;
    }
    case Icon::Search:
        p.drawEllipse(QPointF(11, 11), 7, 7);
        p.drawLine(QPointF(20, 20), QPointF(16, 16));
        break;
    case Icon::Shield:
        p.drawPath(shield());
        break;
    case Icon::ShieldAlert:
        p.drawPath(shield());
        p.drawLine(QPointF(12, 8), QPointF(12, 13));
        p.drawPoint(QPointF(12, 16));
        break;
    case Icon::External: {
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
        break;
    }
    case Icon::Copy: {
        p.drawRoundedRect(QRectF(9, 9, 12, 12), 2, 2);
        QPainterPath b;
        b.moveTo(5, 15);
        b.lineTo(5, 5);
        b.quadTo(5, 3, 7, 3);
        b.lineTo(17, 3);
        p.drawPath(b);
        break;
    }
    case Icon::Trash:
        p.drawLine(QPointF(3, 6), QPointF(21, 6));
        p.drawPath(roundedCornerPath({{8, 6}, {8, 4}, {16, 4}, {16, 6}}));
        p.drawPath(roundedCornerPath({{6, 6}, {7, 20}, {17, 20}, {18, 6}}));
        break;
    case Icon::TrashX:   // trash can with a cross: gone for good
        p.drawLine(QPointF(3, 6), QPointF(21, 6));
        p.drawPath(roundedCornerPath({{8, 6}, {8, 4}, {16, 4}, {16, 6}}));
        p.drawPath(roundedCornerPath({{6, 6}, {7, 20}, {17, 20}, {18, 6}}));
        p.drawLine(QPointF(9.8, 10.3), QPointF(14.2, 15.7));
        p.drawLine(QPointF(14.2, 10.3), QPointF(9.8, 15.7));
        break;
    }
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

// --- IconButton ---

IconButton::IconButton(Icon icon, int side, int iconSize, QWidget* parent)
    : QAbstractButton(parent), m_icon(icon), m_side(side), m_iconSize(iconSize)
{
    setFixedSize(side, side);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::TabFocus);
    setAttribute(Qt::WA_Hover);
}

void IconButton::enterEvent(QEnterEvent* e) {
    m_hover = true;
    update();
    QAbstractButton::enterEvent(e);
}

void IconButton::leaveEvent(QEvent* e) {
    m_hover = false;
    update();
    QAbstractButton::leaveEvent(e);
}

void IconButton::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const bool lit = isEnabled() && (m_hover || isDown());
    if (lit) {
        p.setPen(Qt::NoPen);
        p.setBrush(Theme::HoverFill);
        p.drawRoundedRect(rect(), 7, 7);
    }
    QColor c = !isEnabled() ? QColor(0x3E, 0x46, 0x57) : lit ? Theme::TextStrong : Theme::TextMuted;
    const double off = (m_side - m_iconSize) / 2.0;
    Icons::paint(p, m_icon, QRectF(off, off, m_iconSize, m_iconSize), c, 2.0);
}

// --- LogoMark ---

LogoMark::LogoMark(bool withName, QWidget* parent) : QWidget(parent), m_withName(withName) {
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

QSize LogoMark::sizeHint() const {
    if (!m_withName) return {18, 18};
    QFontMetrics fm(Theme::font(14, QFont::Bold));
    return {18 + 10 + fm.horizontalAdvance(QStringLiteral("Scandisko")) + 1, 20};
}

void LogoMark::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const double y = (height() - 18) / 2.0;
    Icons::paint(p, Icon::Logo, QRectF(0, y, 18, 18), Theme::Accent);
    if (m_withName) {
        QFont f = Theme::font(14, QFont::Bold);
        f.setLetterSpacing(QFont::PercentageSpacing, 99);
        p.setFont(f);
        p.setPen(Theme::Text);
        p.drawText(QRectF(28, 0, width() - 28, height()), Qt::AlignVCenter | Qt::AlignLeft,
                   QStringLiteral("Scandisko"));
    }
}
