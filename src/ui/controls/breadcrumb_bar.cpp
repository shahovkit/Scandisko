#include "ui/controls/breadcrumb_bar.h"
#include "core/scan_tree.h"
#include "ui/style/icons.h"
#include "ui/style/theme.h"
#include <QFont>
#include <QFontMetricsF>
#include <QMouseEvent>
#include <QPainter>
#include <QRectF>
#include <algorithm>

BreadcrumbBar::BreadcrumbBar(QWidget* parent) : QWidget(parent) {
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setFixedHeight(28);
}

void BreadcrumbBar::setCrumbs(const QStringList& names, const QVector<NodeIndex>& nodes) {
    m_names = names;
    m_nodes = nodes;
    m_hover = -1;
    update();
}

QVector<BreadcrumbBar::Item> BreadcrumbBar::layoutItems() const {
    const QFont normal = Theme::font(13, QFont::Medium);
    const QFont last = Theme::font(13, QFont::DemiBold);
    const double chevron = 12, padX = 6;
    const int n = static_cast<int>(m_names.size());

    auto textW = [&](int i) {
        return QFontMetricsF(i == n - 1 ? last : normal).horizontalAdvance(m_names[i]);
    };

    // Drop leading crumbs (after an ellipsis) until the rest fits.
    int first = 0;
    const double ellipsisW = QFontMetricsF(normal).horizontalAdvance(QStringLiteral("…")) + 2 * padX;
    auto total = [&](int from) {
        double w = from > 0 ? ellipsisW + chevron : 0;
        for (int i = from; i < n; ++i) w += textW(i) + 2 * padX + (i > from ? chevron : 0);
        return w;
    };
    while (first < n - 1 && total(first) > width()) ++first;

    QVector<Item> items;
    double x = 0;
    if (first > 0) {
        items.append({QStringLiteral("…"), m_nodes[first - 1], QRectF(x, 2, ellipsisW, 24), false, false});
        x += ellipsisW;
    }
    for (int i = first; i < n; ++i) {
        const bool chev = i > first || first > 0;
        if (chev) x += chevron;
        double w = textW(i) + 2 * padX;
        QString text = m_names[i];
        if (x + w > width()) {
            w = std::max(0.0, width() - x);
            text = QFontMetricsF(i == n - 1 ? last : normal)
                       .elidedText(text, Qt::ElideMiddle, std::max(0.0, w - 2 * padX));
        }
        items.append({text, m_nodes[i], QRectF(x, 2, w, 24), i == n - 1, chev});
        x += w;
    }
    return items;
}

void BreadcrumbBar::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const auto items = layoutItems();
    for (int i = 0; i < items.size(); ++i) {
        const Item& it = items[i];
        if (it.chevronBefore)
            Icons::paint(p, Icon::ChevronRight, QRectF(it.rect.left() - 12, 8, 12, 12), Theme::CrumbChevron,
                         2.2);
        const bool hover = i == m_hover && !it.isLast;
        if (hover) {
            p.setPen(Qt::NoPen);
            p.setBrush(Theme::CrumbHover);
            p.drawRoundedRect(it.rect, 6, 6);
        }
        p.setFont(Theme::font(13, it.isLast ? QFont::DemiBold : QFont::Medium));
        p.setPen(it.isLast ? Theme::TextBright : hover ? Theme::TextStrong : Theme::TextMuted);
        p.drawText(it.rect, Qt::AlignCenter, it.text);
    }
}

void BreadcrumbBar::mouseMoveEvent(QMouseEvent* e) {
    const auto items = layoutItems();
    int h = -1;
    for (int i = 0; i < items.size(); ++i)
        if (items[i].rect.contains(e->position()) && !items[i].isLast) h = i;
    if (h != m_hover) {
        m_hover = h;
        setCursor(h >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
        update();
    }
}

void BreadcrumbBar::mousePressEvent(QMouseEvent* e) {
    if (e->button() != Qt::LeftButton) return;
    const auto items = layoutItems();
    for (const auto& it : items) {
        if (it.rect.contains(e->position()) && !it.isLast) {
            emit crumbClicked(it.node);
            return;
        }
    }
    e->ignore();   // not on a link: to the toolbar, which drags the window
}

void BreadcrumbBar::leaveEvent(QEvent*) {
    m_hover = -1;
    update();
}
