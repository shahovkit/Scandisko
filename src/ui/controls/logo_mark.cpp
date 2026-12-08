#include "ui/controls/logo_mark.h"
#include "ui/style/icons.h"
#include "ui/style/theme.h"
#include <QFont>
#include <QFontMetrics>
#include <QPainter>
#include <QRectF>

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
