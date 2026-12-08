#include "ui/chart/legend_widget.h"
#include "core/file_types.h"
#include "ui/style/palette.h"
#include "ui/style/theme.h"
#include <QBrush>
#include <QImage>
#include <QPainter>
#include <QTransform>
#include <algorithm>
#include <cmath>

namespace {

// Diagonal stripes for the swatches of the two special root entries.
QBrush swatchStripes(ColorKey key) {
    const bool free = key == ColorKey::Free;
    const QColor a = free ? QColor(0x13, 0x18, 0x22) : QColor(0xF5, 0xB8, 0x68);
    const QColor b = free ? QColor(0x2A, 0x33, 0x44) : QColor(0xB9, 0x80, 0x2F);
    QImage img(16, 16, QImage::Format_ARGB32_Premultiplied);
    img.fill(a);
    QPainter p(&img);
    p.fillRect(QRect(0, 0, 8, 16), b);
    p.end();
    QBrush brush(img);
    QTransform t;
    t.rotate(45);
    t.scale(0.25, 0.25);
    brush.setTransform(t);
    return brush;
}

} // namespace

LegendWidget::LegendWidget(QWidget* parent) : QWidget(parent) {
    QSizePolicy sp(QSizePolicy::Preferred, QSizePolicy::Preferred);
    sp.setHeightForWidth(true);
    setSizePolicy(sp);
}

void LegendWidget::setKeys(const QVector<ColorKey>& keys) {
    if (m_keys == keys) return;
    m_keys = keys;
    updateGeometry();
    update();
}

double LegendWidget::itemWidth(ColorKey key) {
    return 7 + 9 + 6 + QFontMetricsF(Theme::font(12)).horizontalAdvance(keyLabel(key)) + 7;
}

QVector<QVector<int>> LegendWidget::rows(const QVector<ColorKey>& keys, int width) {
    const double maxW = std::min(width, 720);
    QVector<QVector<int>> out;
    double x = 0;
    for (int i = 0; i < keys.size(); ++i) {
        const double w = itemWidth(keys[i]);
        if (out.isEmpty() || (x + w > maxW && !out.last().isEmpty())) {
            out.append(QVector<int>());
            x = 0;
        }
        out.last().append(i);
        x += w + 2;
    }
    return out;
}

int LegendWidget::reservedHeight(int width) {
    QVector<ColorKey> every;
    for (int k = 0; k < static_cast<int>(ColorKey::Count); ++k) every.append(static_cast<ColorKey>(k));
    return static_cast<int>(rows(every, width).size()) * 22;
}

QSize LegendWidget::sizeHint() const {
    return {400, heightForWidth(width() > 0 ? width() : 700)};
}

void LegendWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QFont f = Theme::font(12);
    p.setFont(f);
    const auto lines = rows(m_keys, width());
    // Centered in the room kept for every kind.
    double y = std::floor((height() - lines.size() * 22) / 2.0);
    for (const auto& row : lines) {
        double rowW = -2;
        for (int i : row) rowW += itemWidth(m_keys[i]) + 2;
        double x = (width() - rowW) / 2.0;
        for (int i : row) {
            const ColorKey key = m_keys[i];
            const QRectF sw(x + 7, y + 11 - 4.5, 9, 9);
            p.setPen(Qt::NoPen);
            if (key == ColorKey::Free || key == ColorKey::Inaccessible)
                p.setBrush(swatchStripes(key));
            else
                p.setBrush(keyColor(key));
            p.drawRoundedRect(sw, 3, 3);
            p.setPen(QColor(0xAE, 0xB7, 0xC6));
            p.drawText(QRectF(sw.right() + 6, y, itemWidth(key), 22), Qt::AlignLeft | Qt::AlignVCenter,
                       keyLabel(key));
            x += itemWidth(key) + 2;
        }
        y += 22;
    }
}
