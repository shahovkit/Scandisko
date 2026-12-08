#include "ui/controls/folder_button.h"
#include "i18n/strings.h"
#include "ui/style/icons.h"
#include "ui/style/theme.h"
#include <QPainter>
#include <QPen>
#include <QRectF>

FolderButton::FolderButton(QWidget* parent) : QAbstractButton(parent) {
    setCursor(Qt::PointingHandCursor);
    setAttribute(Qt::WA_Hover);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setFixedHeight(58);
}

void FolderButton::enterEvent(QEnterEvent* e) {
    m_hover = true;
    update();
    QAbstractButton::enterEvent(e);
}
void FolderButton::leaveEvent(QEvent* e) {
    m_hover = false;
    update();
    QAbstractButton::leaveEvent(e);
}

void FolderButton::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    auto& s = Strings::instance();

    const QRectF box = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    QPen dash(m_hover || hasFocus() ? Theme::DashBorderHover : Theme::DashBorder, 1, Qt::CustomDashLine);
    dash.setDashPattern({4, 3});
    p.setPen(dash);
    p.setBrush(m_hover ? Theme::Card : Qt::transparent);
    p.drawRoundedRect(box, 12, 12);

    const QRectF tile(14, (height() - 36) / 2.0, 36, 36);
    p.setPen(Qt::NoPen);
    p.setBrush(Theme::FolderTile);
    p.drawRoundedRect(tile, 9, 9);
    Icons::paint(p, Icon::Folder, QRectF(tile.center().x() - 8.5, tile.center().y() - 8.5, 17, 17),
                 Theme::Accent, 1.8);

    const double x = tile.right() + 12;
    const double w = width() - x - 40;
    p.setFont(Theme::font(13, QFont::DemiBold));
    p.setPen(Theme::Text);
    p.drawText(QRectF(x, tile.top() - 1, w, 19), Qt::AlignLeft | Qt::AlignVCenter, s.t("drives.folder"));
    p.setFont(Theme::font(12));
    p.setPen(Theme::TextDim);
    p.drawText(QRectF(x, tile.top() + 19, w, 17), Qt::AlignLeft | Qt::AlignVCenter,
               s.t("drives.folder_hint"));

    Icons::paint(p, Icon::ChevronRight, QRectF(width() - 30, (height() - 16) / 2.0, 16, 16), Theme::Chevron,
                 2.0);
}
