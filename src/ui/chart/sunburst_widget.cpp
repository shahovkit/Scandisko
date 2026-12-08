#include "ui/chart/sunburst_widget.h"
#include "core/app_types.h"
#include "core/file_types.h"
#include "core/scan_tree.h"
#include "i18n/strings.h"
#include "ui/chart/ring_geometry.h"
#include "ui/chart/sunburst_layout.h"
#include "ui/chart/sunburst_painting.h"
#include "ui/style/theme.h"
#include <QContextMenuEvent>
#include <QCursor>
#include <QFont>
#include <QFontMetricsF>
#include <QImage>
#include <QMouseEvent>
#include <QPainter>
#include <QRect>
#include <QRectF>
#include <algorithm>
#include <cmath>

using SunburstPainting::blit;
using SunburstPainting::paintSegment;

SunburstWidget::SunburstWidget(QWidget* parent) : QWidget(parent) {
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void SunburstWidget::setData(ScanTree* tree, NodeIndex root, const QSet<NodeIndex>& expandedSmallGroups,
                             SizeMode mode) {
    const qint64 rootSize = (tree && root != NoNode) ? tree->size(root) : -1;
    const qint64 rootLogical = (tree && root != NoNode) ? tree->logicalSize(root) : -1;
    const bool changed = m_tree != tree || m_rootIdx != root || m_rootSize != rootSize
        || m_rootLogicalSize != rootLogical || m_mode != mode || m_expandedSmallGroups != expandedSmallGroups;
    if (!changed) return;
    m_tree = tree;
    m_rootIdx = root;
    m_rootSize = rootSize;
    m_rootLogicalSize = rootLogical;
    m_mode = mode;
    m_expandedSmallGroups = expandedSmallGroups;
    m_hoveredIndex = -1;
    m_menuIndex = -1;
    m_layout.build(m_tree, m_rootIdx, m_expandedSmallGroups, m_mode);
    m_cacheValid = false;
    update();
    emit hoverChanged();
    emit legendChanged();
}

void SunburstWidget::setRootLabel(const QString& label) {
    if (m_rootLabel == label) return;
    m_rootLabel = label;
    update();
}

void SunburstWidget::setShowLabels(bool on) {
    if (m_showLabels == on) return;
    m_showLabels = on;
    m_cacheValid = false;
    update();
}

void SunburstWidget::setDiscoTime(double seconds) {
    m_discoTime = seconds;
    m_centerDisc = QImage();
    update();
}

const ArcSegment* SunburstWidget::hoveredSegment() const {
    return segment(m_menuIndex >= 0 ? m_menuIndex : m_hoveredIndex);
}

void SunburstWidget::setMenuSegment(int index) {
    m_menuIndex = index;
    if (index < 0) {
        // The pointer has usually moved off while the menu was open.
        const QPoint local = mapFromGlobal(QCursor::pos());
        m_hoveredIndex = rect().contains(local) ? hitTest(local) : -1;
    }
    update();
    emit hoverChanged();
}

// --- Geometry ---

double SunburstWidget::scale() const {
    return std::min(width(), height()) / RingGeometry::ViewBox;
}

QPointF SunburstWidget::chartCenter() const {
    return {width() / 2.0, height() / 2.0};
}

int SunburstWidget::hitTest(const QPointF& pos) const {
    return m_layout.hitTest(pos, chartCenter(), scale());
}

// --- Painting ---

void SunburstWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QPointF c = chartCenter();
    const double s = scale();
    if (s <= 0) return;

    SunburstPainting::paintTicks(p, c, s);
    const qreal dpr = devicePixelRatioF();
    updateCache(c, s, dpr);
    updateCenterDisc(c, s, dpr);

    const int hov = m_menuIndex >= 0 ? m_menuIndex : m_hoveredIndex;
    if (hov > 0)
        paintHovered(p, hov, c, s, dpr);
    else
        p.drawPixmap(0, 0, m_cache);

    blit(p, m_centerDiscAt, m_centerDisc, dpr);
    paintCenterText(p, c, s);
}

void SunburstWidget::updateCache(QPointF c, double s, qreal dpr) {
    const QSize native(static_cast<int>(width() * dpr), static_cast<int>(height() * dpr));
    if (m_cacheValid && m_cache.size() == native) return;
    const QVector<ArcSegment>& segments = m_layout.segments();
    m_cache = QPixmap(native);
    m_cache.setDevicePixelRatio(dpr);
    m_cache.fill(Qt::transparent);
    QPainter cp(&m_cache);
    cp.setRenderHint(QPainter::Antialiasing);
    for (int i = 1; i < segments.size(); ++i) paintSegment(cp, segments[i], c, s, false);
    m_labels.clear();
    if (m_showLabels) {
        m_labels.resize(segments.size());
        for (int i = 1; i < segments.size(); ++i) {
            m_labels[i] = SunburstPainting::makeLabel(segments[i], c, s, dpr);
            if (!m_labels[i].image.isNull()) blit(cp, m_labels[i].at, m_labels[i].image, dpr);
        }
    }
    m_centerDisc = QImage();
    m_cacheValid = true;
}

void SunburstWidget::updateCenterDisc(QPointF c, double s, qreal dpr) {
    if (!m_centerDisc.isNull()) return;
    const double r = 114 * s + 1;   // the ball's glow reaches a little past the disc
    const QRect device =
        QRectF((c.x() - r) * dpr, (c.y() - r) * dpr, 2 * r * dpr, 2 * r * dpr).toAlignedRect();
    m_centerDisc = QImage(device.size(), QImage::Format_ARGB32_Premultiplied);
    m_centerDisc.fill(Qt::transparent);
    QPainter q(&m_centerDisc);
    q.setRenderHint(QPainter::Antialiasing);
    q.translate(-QPointF(device.topLeft()));
    q.scale(dpr, dpr);
    SunburstPainting::paintCenterDisc(q, c, s, m_discoTime);
    m_centerDiscAt = device.topLeft();
}

void SunburstWidget::paintHovered(QPainter& p, int hovered, QPointF c, double s, qreal dpr) const {
    const QVector<ArcSegment>& segments = m_layout.segments();
    p.setOpacity(0.3);
    p.drawPixmap(0, 0, m_cache);
    p.setOpacity(1.0);
    for (int i = 1; i < segments.size(); ++i)
        if (i != hovered && m_layout.isRelated(i, hovered)) paintSegment(p, segments[i], c, s, false);
    paintSegment(p, segments[hovered], c, s, true);
    for (int i = 1; i < m_labels.size(); ++i)
        if (!m_labels[i].image.isNull() && m_layout.isRelated(i, hovered))
            blit(p, m_labels[i].at, m_labels[i].image, dpr);
}

qint64 SunburstWidget::freeBytes() const {
    qint64 bytes = -1;
    auto addFree = [&](NodeIndex parent) {
        for (NodeIndex ch = m_tree->firstChild(parent); ch != NoNode; ch = m_tree->nextSibling(ch))
            if (m_tree->kind(ch) == ScanNodeKind::FreeSpace)
                bytes = std::max<qint64>(bytes, 0) + nodeValue(*m_tree, ch, m_mode);
    };
    addFree(m_rootIdx);
    if (m_tree->hasVirtualRoot())
        for (NodeIndex d = m_tree->firstChild(m_rootIdx); d != NoNode; d = m_tree->nextSibling(d)) addFree(d);
    return bytes;
}

void SunburstWidget::centerTexts(QString& label, QString& big, QString& sub) const {
    auto& str = Strings::instance();
    const ArcSegment& root = m_layout.segments()[0];
    const ArcSegment* hov = hoveredSegment();
    const bool atTop = m_tree && m_rootIdx == m_tree->root();

    if (hov && hov->depth > 0) {
        const qint64 rv = value(root);
        const double pct = rv > 0 ? 100.0 * value(*hov) / rv : 0.0;
        label = hov->name;
        big = formatSize(value(*hov));
        sub = str.t("center.percent_of",
                    {{"pct", QString::number(pct, 'f', 1)},
                     {"name", atTop && !m_rootLabel.isEmpty() ? m_rootLabel : root.name}});
    } else if (atTop) {
        label = m_rootLabel.isEmpty() ? root.name : m_rootLabel;
        big = formatSize(value(root));
        const qint64 free = freeBytes();
        if (free >= 0)
            sub = str.t("center.used_free",
                        {{"used", formatSize(value(root) - free)}, {"free", formatSize(free)}});
        else
            sub = str.t("center.items", {{"count", QString::number(m_tree->childCount(m_rootIdx))}});
    } else {
        label = root.name;
        big = formatSize(value(root));
        sub = str.t("center.items_up", {{"count", QString::number(m_tree->childCount(m_rootIdx))}});
    }
}

void SunburstWidget::paintCenterText(QPainter& p, QPointF c, double s) const {
    if (m_layout.segments().isEmpty()) return;
    const double R = RingGeometry::CenterRadius * s;
    QString label, big, sub;
    centerTexts(label, big, sub);

    const double fs = std::clamp(s, 0.7, 1.5);
    QFont fLabel = Theme::font(std::max(9, int(std::lround(12 * fs))));
    QFont fBig = Theme::font(std::max(18, int(std::lround(32 * fs))), QFont::Bold);
    fBig.setLetterSpacing(QFont::PercentageSpacing, 97);
    const QFont& fSub = fLabel;
    const QFontMetricsF mL(fLabel), mB(fBig), mS(fSub);

    const double gap = 2 * fs;
    const double h = mL.height() + mB.height() + mS.height() + 2 * gap;
    double y = c.y() - h / 2.0;
    const double wLabel = 160 * s, wSub = 170 * s;

    p.setFont(fLabel);
    p.setPen(Theme::TextMuted);
    p.drawText(QRectF(c.x() - wLabel / 2, y, wLabel, mL.height()), Qt::AlignCenter,
               mL.elidedText(label, Qt::ElideMiddle, wLabel));
    y += mL.height() + gap;
    p.setFont(fBig);
    p.setPen(Theme::TextStrong);
    p.drawText(QRectF(c.x() - R, y, 2 * R, mB.height()), Qt::AlignCenter, big);
    y += mB.height() + gap;
    p.setFont(fSub);
    p.setPen(Theme::TextFaint);
    p.drawText(QRectF(c.x() - wSub / 2, y, wSub, mS.height()), Qt::AlignCenter,
               mS.elidedText(sub, Qt::ElideRight, wSub));
}

// --- Input ---

void SunburstWidget::setHovered(int index) {
    if (index == m_hoveredIndex) return;
    m_hoveredIndex = index;
    const ArcSegment* seg = segment(index);
    const bool clickable = seg
        && (seg->depth == 0 ? m_tree && m_rootIdx != m_tree->root() : (seg->canOpen || seg->isSmallGroup));
    setCursor(clickable ? Qt::PointingHandCursor : Qt::ArrowCursor);
    update();
    emit hoverChanged();
}

void SunburstWidget::mouseMoveEvent(QMouseEvent* event) {
    if (m_menuIndex >= 0) return;
    setHovered(hitTest(event->position()));
}

void SunburstWidget::mousePressEvent(QMouseEvent* event) {
    if (event->button() != Qt::LeftButton) return;
    const ArcSegment* seg = segment(hitTest(event->position()));
    if (!seg) return;
    if (seg->depth == 0) {
        emit navigateUp();
    } else if (seg->isSmallGroup) {
        emit toggleSmallGroup(seg->smallGroupParent);
    } else if (seg->canOpen) {
        emit navigateInto(seg->nodeIndex);
    }
}

void SunburstWidget::contextMenuEvent(QContextMenuEvent* event) {
    const int idx = hitTest(event->pos());
    if (idx <= 0) return;
    const ArcSegment& seg = m_layout.segments()[idx];
    if (seg.isSmallGroup || seg.kind == ScanNodeKind::FreeSpace || seg.kind == ScanNodeKind::Inaccessible
        || seg.nodeIndex == NoNode)
        return;
    m_hoveredIndex = idx;
    setMenuSegment(idx);
    emit contextMenuRequested(idx, event->globalPos());
}

void SunburstWidget::leaveEvent(QEvent*) {
    if (m_menuIndex >= 0) return;
    setHovered(-1);
}

void SunburstWidget::resizeEvent(QResizeEvent*) {
    m_cacheValid = false;
}
