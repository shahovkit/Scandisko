#include "ui/controls/status_line.h"
#include "ui/style/theme.h"
#include <QFont>
#include <QFontMetricsF>
#include <QPainter>
#include <QRectF>
#include <algorithm>

StatusLine::StatusLine(QWidget* parent) : QWidget(parent) {
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
}

void StatusLine::set(const QColor& chip, const QString& name, const QString& info) {
    m_chip = chip;
    m_name = name;
    m_info = info;
    update();
}

void StatusLine::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF chip(0, (height() - 8) / 2.0, 8, 8);
    p.setPen(Qt::NoPen);
    p.setBrush(m_chip);
    p.drawRoundedRect(chip, 2, 2);

    double x = 18;
    const double maxX = width();
    QFont nameFont = Theme::font(12, QFont::Medium);
    QFont infoFont = Theme::font(12);
    const QFontMetricsF nm(nameFont), im(infoFont);
    // With nothing after it (a full path) the name may take the whole line.
    const double nameRoom = m_info.isEmpty() ? maxX - x : std::min(maxX - x, maxX * 0.6);
    const QString name = nm.elidedText(m_name, Qt::ElideMiddle, std::max(0.0, nameRoom));
    p.setFont(nameFont);
    p.setPen(Theme::Text);
    p.drawText(QRectF(x, 0, maxX - x, height()), Qt::AlignLeft | Qt::AlignVCenter, name);
    x += nm.horizontalAdvance(name) + 6;
    if (x < maxX && !m_info.isEmpty()) {
        p.setFont(infoFont);
        p.setPen(Theme::TextMuted);
        p.drawText(QRectF(x, 0, maxX - x, height()), Qt::AlignLeft | Qt::AlignVCenter,
                   im.elidedText(m_info, Qt::ElideRight, maxX - x));
    }
}
