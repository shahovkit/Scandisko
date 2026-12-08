#include "ui/controls/icon_button.h"
#include "ui/style/icons.h"
#include "ui/style/theme.h"
#include <QColor>
#include <QPainter>
#include <QRectF>

IconButton::IconButton(Icon icon, int side, int iconSize, QWidget* parent)
    : QAbstractButton(parent),
      m_icon(icon),
      m_side(side),
      m_iconSize(iconSize) {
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
