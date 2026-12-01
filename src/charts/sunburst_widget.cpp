#include "sunburst_widget.h"
#include "chart_colors.h"
#include "i18n/strings.h"
#include <QPainter>
#include <QMouseEvent>
#include <QContextMenuEvent>
#include <QMenu>
#include <QStack>
#include <QToolTip>
#include <cmath>
#include <algorithm>

static const int MaxDepth = 6;
static const double Pi = 3.14159265358979323846;

SunburstWidget::SunburstWidget(QWidget* parent)
    : QWidget(parent)
{
    setMouseTracking(true);
    m_hoverTimer.start();
}

void SunburstWidget::setData(ScanTree* tree, NodeIndex root,
                             const QSet<NodeIndex>& expandedSmallGroups) {
    qint64 rootSize = (tree && root != NoNode) ? tree->size(root) : -1;
    bool changed = (m_tree != tree || m_rootIdx != root || m_rootSize != rootSize
                    || m_expandedSmallGroups != expandedSmallGroups);
    m_tree = tree;
    m_rootIdx = root;
    m_rootSize = rootSize;
    m_expandedSmallGroups = expandedSmallGroups;
    if (changed) {
        buildSegments();
        invalidateCache();
        m_hoveredIndex = -1;
        update();
    }
}

void SunburstWidget::invalidateCache() {
    m_cacheValid = false;
    m_hitPaths.clear();
}

double SunburstWidget::getInnerRadius(int depth, double maxRadius) const {
    if (depth == 0) return 0;
    static const double radii[] = {0.0, 0.25, 0.45, 0.61, 0.75, 0.86, 0.94};
    if (depth < 7) return radii[depth] * maxRadius;
    return 0.94 * maxRadius;
}

double SunburstWidget::getOuterRadius(int depth, double maxRadius) const {
    static const double radii[] = {0.25, 0.45, 0.61, 0.75, 0.86, 0.94, 1.0};
    if (depth < 7) return radii[depth] * maxRadius;
    return maxRadius;
}

void SunburstWidget::buildSegments() {
    m_segments.clear();
    if (!m_tree || m_rootIdx == NoNode || m_tree->size(m_rootIdx) == 0) return;

    qint64 rootSize = m_tree->size(m_rootIdx);

    struct StackItem {
        NodeIndex idx;
        int depth;
        double startAngle;
        double availableAngle;
    };

    QStack<StackItem> stack;
    stack.push({m_rootIdx, 0, 0.0, 2.0 * Pi});

    while (!stack.isEmpty()) {
        auto item = stack.pop();
        NodeIndex idx = item.idx;
        int depth = item.depth;

        if (m_tree->size(idx) == 0) continue;

        QString nodeName = m_tree->name(idx);
        ScanNodeKind nodeKind = m_tree->kind(idx);

        // Add arc for this node (skip root at depth 0 - it's the center)
        if (depth > 0) {
            m_segments.append({
                item.startAngle, item.availableAngle, depth,
                displayName(nodeName, nodeKind), idx, nodeKind, m_tree->size(idx),
                m_tree->logicalSize(idx),
                getCategoryColor(nodeKind, nodeName, depth),
                false, NoNode
            });
        }

        // Process children
        if (m_tree->childCount(idx) > 0 && depth < MaxDepth) {
            bool isExpanded = m_expandedSmallGroups.contains(idx);
            double effectiveThreshold = isExpanded ? 0.0 : 0.003;

            auto grouped = groupSmallItems(*m_tree, idx, rootSize, effectiveThreshold);

            // Sort significant children by size descending
            std::sort(grouped.significant.begin(), grouped.significant.end(),
                      [this](NodeIndex a, NodeIndex b) { return m_tree->size(a) > m_tree->size(b); });

            double childStartAngle = item.startAngle;
            QVector<StackItem> allChildren;

            for (NodeIndex childIdx : grouped.significant) {
                if (m_tree->size(childIdx) == 0) continue;
                double fraction = static_cast<double>(m_tree->size(childIdx)) / m_tree->size(idx);
                double childAngle = fraction * item.availableAngle;
                allChildren.append({childIdx, depth + 1, childStartAngle, childAngle});
                childStartAngle += childAngle;
            }

            // Add small group pseudo-segment
            if (grouped.hasSmallGroup && grouped.smallGroup.size > 0) {
                double fraction = static_cast<double>(grouped.smallGroup.size) / m_tree->size(idx);
                double childAngle = fraction * item.availableAngle;
                m_segments.append({
                    childStartAngle, childAngle, depth + 1,
                    grouped.smallGroup.name,
                    NoNode,  // no real node
                    grouped.smallGroup.kind,
                    grouped.smallGroup.size,
                    grouped.smallGroup.logicalSize,
                    QColor(0x88, 0x88, 0x88),
                    true, idx  // parent for toggle
                });
            }

            // Push children in reverse order (stack is LIFO)
            for (int i = allChildren.size() - 1; i >= 0; --i)
                stack.push(allChildren[i]);
        }
    }

    // Insert center circle for root at position 0
    QString rootName = m_tree->name(m_rootIdx);
    ScanNodeKind rootKind = m_tree->kind(m_rootIdx);
    m_segments.prepend({
        0.0, 2.0 * Pi, 0,
        displayName(rootName, rootKind), m_rootIdx, rootKind, m_tree->size(m_rootIdx),
        m_tree->logicalSize(m_rootIdx),
        getCategoryColor(rootKind, rootName, 0),
        false, NoNode
    });
}

void SunburstWidget::buildHitPaths() {
    m_hitPaths.clear();
    QPointF center(width() / 2.0, height() / 2.0);
    double maxRadius = std::min(width(), height()) / 2.0 - 2;

    for (int i = 0; i < m_segments.size(); ++i) {
        const auto& seg = m_segments[i];
        double innerR = getInnerRadius(seg.depth, maxRadius);
        double outerR = getOuterRadius(seg.depth, maxRadius);

        if (seg.depth == 0) {
            QPainterPath path;
            path.addEllipse(center, outerR, outerR);
            m_hitPaths.append(path);
        } else {
            double startAngle = seg.startAngle - Pi / 2.0;
            QPainterPath path;
            // Outer arc
            QRectF outerRect(center.x() - outerR, center.y() - outerR, outerR * 2, outerR * 2);
            path.arcMoveTo(outerRect, -startAngle * 180.0 / Pi);
            path.arcTo(outerRect, -startAngle * 180.0 / Pi, -seg.sweepAngle * 180.0 / Pi);

            // Line to inner ring
            double endAngle = startAngle + seg.sweepAngle;
            path.lineTo(center.x() + innerR * std::cos(endAngle),
                        center.y() + innerR * std::sin(endAngle));

            // Inner arc (reverse)
            QRectF innerRect(center.x() - innerR, center.y() - innerR, innerR * 2, innerR * 2);
            path.arcTo(innerRect, -endAngle * 180.0 / Pi, seg.sweepAngle * 180.0 / Pi);

            path.closeSubpath();
            m_hitPaths.append(path);
        }
    }
    m_lastSize = size();
}

int SunburstWidget::hitTest(const QPointF& pos) const {
    // Reverse order: deeper segments on top
    for (int i = m_hitPaths.size() - 1; i >= 0; --i) {
        if (m_hitPaths[i].contains(pos))
            return i;
    }
    return -1;
}

QPainterPath SunburstWidget::buildArcPath(QPointF center, double innerR, double outerR,
                                           double startAngle, double sweepAngle) const {
    QPainterPath path;
    double thickness = outerR - innerR;
    const double fixedRadius = 5.0;
    double arcLenOuter = outerR * std::abs(sweepAngle);
    double cr = std::min(fixedRadius, std::min(thickness * 0.4, arcLenOuter * 0.25));

    if (cr < 1.0 || sweepAngle < 0.02) {
        // Simple path without rounding
        QRectF outerRect(center.x() - outerR, center.y() - outerR, outerR * 2, outerR * 2);
        path.arcMoveTo(outerRect, -startAngle * 180.0 / Pi);
        path.arcTo(outerRect, -startAngle * 180.0 / Pi, -sweepAngle * 180.0 / Pi);

        double endAngle = startAngle + sweepAngle;
        path.lineTo(center.x() + innerR * std::cos(endAngle),
                    center.y() + innerR * std::sin(endAngle));

        QRectF innerRect(center.x() - innerR, center.y() - innerR, innerR * 2, innerR * 2);
        path.arcTo(innerRect, -endAngle * 180.0 / Pi, sweepAngle * 180.0 / Pi);
        path.closeSubpath();
        return path;
    }

    // Rounded corners
    double cornerAngleOuter = cr / outerR;
    double cornerAngleInner = cr / innerR;
    double endAngle = startAngle + sweepAngle;

    double outerStart = startAngle + cornerAngleOuter;
    double outerEnd = endAngle - cornerAngleOuter;
    double innerEnd = endAngle - cornerAngleInner;

    // Outer-start corner
    path.moveTo(center.x() + (outerR - cr) * std::cos(startAngle),
                center.y() + (outerR - cr) * std::sin(startAngle));

    // Arc to outer ring
    QPointF outerStartPt(center.x() + outerR * std::cos(outerStart),
                         center.y() + outerR * std::sin(outerStart));
    path.quadTo(center.x() + outerR * std::cos(startAngle),
                center.y() + outerR * std::sin(startAngle),
                outerStartPt.x(), outerStartPt.y());

    // Outer arc
    QRectF outerRect(center.x() - outerR, center.y() - outerR, outerR * 2, outerR * 2);
    path.arcTo(outerRect, -outerStart * 180.0 / Pi, -(outerEnd - outerStart) * 180.0 / Pi);

    // Outer-end corner
    QPointF outerEndRadial(center.x() + (outerR - cr) * std::cos(endAngle),
                           center.y() + (outerR - cr) * std::sin(endAngle));
    path.quadTo(center.x() + outerR * std::cos(endAngle),
                center.y() + outerR * std::sin(endAngle),
                outerEndRadial.x(), outerEndRadial.y());

    // Radial line to inner ring
    path.lineTo(center.x() + (innerR + cr) * std::cos(endAngle),
                center.y() + (innerR + cr) * std::sin(endAngle));

    // Inner-end corner
    QPointF innerEndPt(center.x() + innerR * std::cos(innerEnd),
                       center.y() + innerR * std::sin(innerEnd));
    path.quadTo(center.x() + innerR * std::cos(endAngle),
                center.y() + innerR * std::sin(endAngle),
                innerEndPt.x(), innerEndPt.y());

    // Inner arc (reverse)
    double innerStart = startAngle + cornerAngleInner;
    QRectF innerRect(center.x() - innerR, center.y() - innerR, innerR * 2, innerR * 2);
    path.arcTo(innerRect, -innerEnd * 180.0 / Pi, (innerEnd - innerStart) * 180.0 / Pi);

    // Inner-start corner
    QPointF innerStartRadial(center.x() + (innerR + cr) * std::cos(startAngle),
                             center.y() + (innerR + cr) * std::sin(startAngle));
    path.quadTo(center.x() + innerR * std::cos(startAngle),
                center.y() + innerR * std::sin(startAngle),
                innerStartRadial.x(), innerStartRadial.y());

    path.closeSubpath();
    return path;
}

void SunburstWidget::drawLabel(QPainter& painter, QPointF center, const ArcSegment& seg,
                                double innerR, double outerR, double /*maxRadius*/) const {
    double midR = (innerR + outerR) / 2.0;
    double thickness = outerR - innerR;

    // Font size scales with ring thickness
    double fontSize = std::clamp(thickness * 0.55, 7.0, 13.0);
    QFont font = painter.font();
    font.setPixelSize(static_cast<int>(fontSize));
    painter.setFont(font);

    const double padding = 5.0;
    double availableArcLen = midR * seg.sweepAngle - padding * 2;
    if (availableArcLen <= 0) return;

    // Check text height fits
    QFontMetricsF fm(font);
    if (fm.height() > thickness - padding * 2) return;

    // Measure characters
    const QString& fullName = seg.name;
    QVector<QPair<QChar, double>> charWidths;
    double totalWidth = 0;
    bool truncated = false;

    for (int i = 0; i < fullName.length(); ++i) {
        double cw = fm.horizontalAdvance(fullName[i]);
        if (totalWidth + cw > availableArcLen) {
            if (charWidths.size() >= 2)
                truncated = true;
            break;
        }
        charWidths.append({fullName[i], cw});
        totalWidth += cw;
    }

    if (charWidths.isEmpty()) return;
    if (charWidths.size() < 2 && fullName.length() > 1) return;

    // Add ".." if truncated
    if (truncated) {
        double dotW = fm.horizontalAdvance('.');
        for (int d = 0; d < 2; ++d) {
            if (totalWidth + dotW <= availableArcLen) {
                charWidths.append({'.', dotW});
                totalWidth += dotW;
            }
        }
    }

    // Determine direction (flip for bottom half)
    double midCanvasAngle = seg.startAngle + seg.sweepAngle / 2.0 - Pi / 2.0;
    double normMid = std::fmod(midCanvasAngle, 2.0 * Pi);
    if (normMid < 0) normMid += 2.0 * Pi;
    bool flipped = (normMid > 0 && normMid < Pi);

    double textAngle = totalWidth / midR;
    double centerAngle = seg.startAngle - Pi / 2.0 + seg.sweepAngle / 2.0;

    painter.save();
    painter.setPen(Qt::white);

    if (flipped) {
        double currentAngle = centerAngle + textAngle / 2.0;
        for (int i = 0; i < charWidths.size(); ++i) {
            double cw = charWidths[i].second;
            double charAngle = cw / midR;
            currentAngle -= charAngle / 2.0;

            painter.save();
            painter.translate(center.x() + midR * std::cos(currentAngle),
                              center.y() + midR * std::sin(currentAngle));
            painter.rotate((currentAngle + Pi / 2.0 + Pi) * 180.0 / Pi);
            painter.drawText(QRectF(-cw / 2.0, -fm.height() / 2.0, cw, fm.height()),
                             Qt::AlignCenter, QString(charWidths[i].first));
            painter.restore();

            currentAngle -= charAngle / 2.0;
        }
    } else {
        double currentAngle = centerAngle - textAngle / 2.0;
        for (int i = 0; i < charWidths.size(); ++i) {
            double cw = charWidths[i].second;
            double charAngle = cw / midR;
            currentAngle += charAngle / 2.0;

            painter.save();
            painter.translate(center.x() + midR * std::cos(currentAngle),
                              center.y() + midR * std::sin(currentAngle));
            painter.rotate((currentAngle + Pi / 2.0) * 180.0 / Pi);
            painter.drawText(QRectF(-cw / 2.0, -fm.height() / 2.0, cw, fm.height()),
                             Qt::AlignCenter, QString(charWidths[i].first));
            painter.restore();

            currentAngle += charAngle / 2.0;
        }
    }

    painter.restore();
}

void SunburstWidget::drawCenterLabel(QPainter& painter, QPointF center,
                                      const ArcSegment& seg, double outerR) const {
    double availW = outerR * 2.0 * 0.85;
    if (availW < 20) return;

    QString sizeText = formatSize(seg.size);

    painter.save();
    painter.setPen(Qt::white);

    QFont nameFont = painter.font();
    nameFont.setPixelSize(std::clamp(static_cast<int>(outerR * 0.18), 9, 16));
    nameFont.setBold(true);
    QFontMetricsF nameFm(nameFont);
    QString name = nameFm.elidedText(seg.name, Qt::ElideMiddle, availW);

    QFont sizeFont = painter.font();
    sizeFont.setPixelSize(std::clamp(static_cast<int>(outerR * 0.16), 8, 14));
    QFontMetricsF sizeFm(sizeFont);

    double nameH = nameFm.height();
    double sizeH = sizeFm.height();
    double totalH = nameH + sizeH;
    double topY = center.y() - totalH / 2.0;

    painter.setFont(nameFont);
    painter.drawText(QRectF(center.x() - availW / 2.0, topY, availW, nameH),
                     Qt::AlignCenter, name);

    painter.setFont(sizeFont);
    painter.drawText(QRectF(center.x() - availW / 2.0, topY + nameH, availW, sizeH),
                     Qt::AlignCenter, sizeText);

    painter.restore();
}

void SunburstWidget::paintBase(QPainter& painter, const QSize& sz) {
    QPointF center(sz.width() / 2.0, sz.height() / 2.0);
    double maxRadius = std::min(sz.width(), sz.height()) / 2.0 - 2;

    QColor borderColor = palette().color(QPalette::Window);
    QPen borderPen(borderColor, 1);

    for (int i = 0; i < m_segments.size(); ++i) {
        const auto& seg = m_segments[i];
        double innerR = getInnerRadius(seg.depth, maxRadius);
        double outerR = getOuterRadius(seg.depth, maxRadius);

        if (seg.depth == 0) {
            painter.setBrush(seg.color);
            painter.setPen(borderPen);
            painter.drawEllipse(center, outerR, outerR);
            drawCenterLabel(painter, center, seg, outerR);
        } else {
            double startAngle = seg.startAngle - Pi / 2.0;
            QPainterPath path = buildArcPath(center, innerR, outerR, startAngle, seg.sweepAngle);
            painter.setBrush(seg.color);
            painter.setPen(borderPen);
            painter.drawPath(path);
        }

        if (seg.depth > 0) {
            drawLabel(painter, center, seg, innerR, outerR, maxRadius);
        }
    }
}

void SunburstWidget::paintEvent(QPaintEvent*) {
    if (m_segments.isEmpty()) return;

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    qreal dpr = devicePixelRatioF();
    QSize nativeSize(static_cast<int>(width() * dpr), static_cast<int>(height() * dpr));
    if (!m_cacheValid || m_cachedPixmap.size() != nativeSize) {
        m_cachedPixmap = QPixmap(nativeSize);
        m_cachedPixmap.setDevicePixelRatio(dpr);
        m_cachedPixmap.fill(Qt::transparent);
        QPainter cachePainter(&m_cachedPixmap);
        cachePainter.setRenderHint(QPainter::Antialiasing);
        paintBase(cachePainter, size());
        m_cacheValid = true;
    }

    painter.drawPixmap(0, 0, m_cachedPixmap);

    // Draw hover highlight
    if (m_hoveredIndex >= 0 && m_hoveredIndex < m_segments.size()) {
        QPointF center(width() / 2.0, height() / 2.0);
        double maxRadius = std::min(width(), height()) / 2.0 - 2;
        const auto& seg = m_segments[m_hoveredIndex];
        double innerR = getInnerRadius(seg.depth, maxRadius);
        double outerR = getOuterRadius(seg.depth, maxRadius);

        QColor highlight(255, 255, 255, 77);
        painter.setBrush(highlight);
        painter.setPen(Qt::NoPen);

        if (seg.depth == 0) {
            painter.drawEllipse(center, outerR, outerR);
        } else {
            double startAngle = seg.startAngle - Pi / 2.0;
            QPainterPath path = buildArcPath(center, innerR, outerR, startAngle, seg.sweepAngle);
            painter.drawPath(path);
        }
    }

    // Draw tooltip
    if (m_hoveredIndex >= 0 && !m_tooltipText.isEmpty()) {
        QFont tooltipFont = font();
        tooltipFont.setPixelSize(12);
        painter.setFont(tooltipFont);
        QFontMetricsF fm(tooltipFont);

        QStringList lines = m_tooltipText.split('\n');
        double maxW = 0;
        for (const auto& line : lines)
            maxW = std::max(maxW, fm.horizontalAdvance(line));

        double tipH = lines.size() * fm.height() + 8;
        double tipW = maxW + 16;
        double tx = m_tooltipPos.x() + 16;
        double ty = m_tooltipPos.y() - 30;
        if (tx + tipW > width()) tx = m_tooltipPos.x() - tipW - 8;
        if (ty < 0) ty = m_tooltipPos.y() + 16;

        QRectF tipRect(tx, ty, tipW, tipH);
        painter.setBrush(QColor(0, 0, 0, 220));
        painter.setPen(Qt::NoPen);
        painter.drawRoundedRect(tipRect, 4, 4);

        painter.setPen(Qt::white);
        double lineY = ty + 4;
        for (const auto& line : lines) {
            painter.drawText(QPointF(tx + 8, lineY + fm.ascent()), line);
            lineY += fm.height();
        }
    }
}

void SunburstWidget::mouseMoveEvent(QMouseEvent* event) {
    // 60fps throttle
    if (m_hoverTimer.elapsed() < 16) return;
    m_hoverTimer.restart();

    if (m_hitPaths.isEmpty() || m_hitPaths.size() != m_segments.size() || m_lastSize != size())
        buildHitPaths();

    QPointF pos = event->position();
    int idx = hitTest(pos);

    if (idx != m_hoveredIndex) {
        m_hoveredIndex = idx;
        if (idx >= 0) {
            const auto& seg = m_segments[idx];
            // Sparse, compressed and small files take a different amount of space
            // on disk than their size. When the two differ as displayed, show both
            // the way macOS Finder does: "21.01 GB (207.63 MB on disk)".
            const QString onDisk = formatSize(seg.size);
            const QString size = formatSize(seg.logicalSize);
            m_tooltipText = seg.name + "\n"
                + (size == onDisk ? onDisk
                                  : Strings::instance().t("tooltip.size_on_disk",
                                                          {{"size", size}, {"on_disk", onDisk}}));
            if (seg.kind == ScanNodeKind::Inaccessible) {
                m_tooltipText += QString::fromUtf8("\n\u26A0\uFE0F To see these files run the app as administrator");
            }
            m_tooltipPos = pos;
            emit hoverChanged(seg.nodeIndex, formatSize(seg.size));
        } else {
            m_tooltipText.clear();
            emit hoverChanged(NoNode, QString());
        }
        update();
    } else if (idx >= 0) {
        m_tooltipPos = pos;
        update();
    }
}

void SunburstWidget::mousePressEvent(QMouseEvent* event) {
    if (event->button() != Qt::LeftButton) return;

    if (m_hitPaths.isEmpty() || m_hitPaths.size() != m_segments.size() || m_lastSize != size())
        buildHitPaths();

    int idx = hitTest(event->position());
    if (idx < 0) return;

    const auto& seg = m_segments[idx];

    // Center circle (current directory) navigates up one level
    if (seg.depth == 0) {
        emit navigateUp();
        return;
    }

    if (seg.isSmallGroup) {
        emit toggleSmallGroup(seg.smallGroupParent);
        return;
    }

    if (seg.kind == ScanNodeKind::Directory) {
        emit navigateInto(seg.nodeIndex);
    } else {
        emit selectNode(seg.nodeIndex);
    }
}

void SunburstWidget::contextMenuEvent(QContextMenuEvent* event) {
    if (m_hitPaths.isEmpty() || m_hitPaths.size() != m_segments.size() || m_lastSize != size())
        buildHitPaths();

    int idx = hitTest(event->pos());
    if (idx < 0) return;

    const auto& seg = m_segments[idx];

    // No context menu for small groups, free space, or inaccessible
    if (seg.isSmallGroup) return;
    if (seg.kind == ScanNodeKind::FreeSpace || seg.kind == ScanNodeKind::Inaccessible) return;

    // Keep segment highlighted while menu is open
    m_hoveredIndex = idx;
    m_contextMenuOpen = true;
    m_tooltipText.clear();
    update();

    auto& s = Strings::instance();
    QMenu menu(this);

    QAction* showAction = menu.addAction(s.t("actions.show_in_explorer"));
    QAction* copyAction = menu.addAction(s.t("actions.copy_path"));
    menu.addSeparator();
    QAction* deleteAction = menu.addAction(s.t("actions.delete"));
    deleteAction->setIcon(QIcon());

    QAction* chosen = menu.exec(event->globalPos());
    if (chosen == showAction) {
        emit showInExplorer(seg.nodeIndex);
    } else if (chosen == copyAction) {
        emit copyPath(seg.nodeIndex);
    } else if (chosen == deleteAction) {
        emit deleteRequested(seg.nodeIndex);
    }

    // Clear highlight after menu closes
    m_contextMenuOpen = false;
    m_hoveredIndex = -1;
    update();
}

void SunburstWidget::leaveEvent(QEvent*) {
    if (m_contextMenuOpen) return;
    if (m_hoveredIndex >= 0) {
        m_hoveredIndex = -1;
        m_tooltipText.clear();
        emit hoverChanged(NoNode, QString());
        update();
    }
}

void SunburstWidget::resizeEvent(QResizeEvent*) {
    invalidateCache();
}

void SunburstWidget::changeEvent(QEvent* event) {
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange) {
        invalidateCache();
        update();
    }
    QWidget::changeEvent(event);
}
