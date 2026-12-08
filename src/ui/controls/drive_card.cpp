#include "ui/controls/drive_card.h"
#include "core/file_types.h"
#include "i18n/strings.h"
#include "platform/system_info.h"
#include "ui/style/icons.h"
#include "ui/style/theme.h"
#include <QDir>
#include <QFont>
#include <QFontMetricsF>
#include <QKeyEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QRectF>
#include <algorithm>
#include <cmath>

namespace {

QString kindLabel(SystemInfo::VolumeKind kind) {
    auto& s = Strings::instance();
    switch (kind) {
    case SystemInfo::VolumeKind::System: return s.t("drives.kind.system");
    case SystemInfo::VolumeKind::Removable: return s.t("drives.kind.removable");
    case SystemInfo::VolumeKind::Network: return s.t("drives.kind.network");
    case SystemInfo::VolumeKind::Optical: return s.t("drives.kind.optical");
    case SystemInfo::VolumeKind::Local: break;
    }
    return s.t("drives.kind.local");
}

int usedPercent(const SystemInfo::Volume& v) {
    if (v.total <= 0) return 0;
    const qint64 used = std::max<qint64>(v.total - v.free, 0);
    return static_cast<int>(std::lround(100.0 * used / v.total));
}

constexpr double Pad = 14;

} // namespace

DriveCard::DriveCard(const SystemInfo::Volume& volume, QWidget* parent)
    : QAbstractButton(parent),
      m_volume(volume) {
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_Hover);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setToolTip(QDir::toNativeSeparators(volume.rootPath));
}

void DriveCard::setSelected(bool on) {
    if (m_selected == on) return;
    m_selected = on;
    update();
}

void DriveCard::enterEvent(QEnterEvent* e) {
    m_hover = true;
    update();
    QAbstractButton::enterEvent(e);
}
void DriveCard::leaveEvent(QEvent* e) {
    m_hover = false;
    update();
    QAbstractButton::leaveEvent(e);
}

void DriveCard::keyPressEvent(QKeyEvent* e) {
    if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) {
        emit activated();
        return;
    }
    QAbstractButton::keyPressEvent(e);
}

void DriveCard::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const int pct = usedPercent(m_volume);
    const bool almostFull = pct >= 90;
    const QColor color = almostFull ? Theme::Warn : Theme::Accent;

    paintCard(p);
    const QRectF tile(Pad, Pad + 4, 36, 36);
    paintTile(p, tile);
    const QRectF ring(width() - Pad - 44, Pad, 44, 44);
    paintUsageRing(p, ring, pct, color);
    const double textX = tile.right() + 12;
    paintName(p, textX, tile.top(), ring.left() - 12 - textX);
    const double barY = Pad + 44 + 12;
    paintUsageBar(p, QRectF(Pad, barY, width() - 2 * Pad, 5), pct, color);
    paintFreeRow(p, QRectF(Pad, barY + 5 + 8, width() - 2 * Pad, 16), almostFull);
}

void DriveCard::paintCard(QPainter& p) const {
    const QRectF box = QRectF(rect()).adjusted(1, 1, -1, -1);
    if (m_selected) {
        QColor glow = Theme::Accent;
        for (int i = 3; i >= 1; --i) {
            glow.setAlpha(10 * (4 - i));
            p.setPen(QPen(glow, i * 2.0));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(box, 12, 12);
        }
    }
    p.setBrush(m_selected ? Theme::CardOn : m_hover ? Theme::CardHover : Theme::Card);
    p.setPen(QPen(m_selected                    ? Theme::Accent
                      : (m_hover || hasFocus()) ? Theme::CardBorderHover
                                                : Theme::CardBorder,
                  m_selected ? 1.5 : 1.0));
    p.drawRoundedRect(box, 12, 12);
}

void DriveCard::paintTile(QPainter& p, const QRectF& tile) const {
    p.setBrush(Theme::TileFill);
    p.setPen(QPen(Theme::TileBorder, 1));
    p.drawRoundedRect(tile.adjusted(0.5, 0.5, -0.5, -0.5), 9, 9);
    Icons::paint(p, Icon::Drive, QRectF(tile.center().x() - 8.5, tile.center().y() - 8.5, 17, 17),
                 Theme::TileIcon, 1.7);

    // Pick mark on the tile's corner: an empty ring, filled with a tick when picked.
    const QRectF mark(tile.right() - 11, tile.top() - 5, 16, 16);
    if (!m_selected) {
        p.setPen(QPen(m_hover ? Theme::PickRingHover : Theme::PickRing, 1.5));
        p.setBrush(m_hover ? Theme::CardHover : Theme::Card);
        p.drawEllipse(mark.adjusted(1, 1, -1, -1));
        return;
    }
    p.setPen(QPen(Theme::CardOn, 2));
    p.setBrush(Theme::Accent);
    p.drawEllipse(mark);
    p.setPen(QPen(Theme::OnAccent, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    QPainterPath t;
    t.moveTo(mark.left() + 4.5, mark.center().y() + 0.2);
    t.lineTo(mark.left() + 7, mark.center().y() + 2.6);
    t.lineTo(mark.right() - 4, mark.center().y() - 2.4);
    p.drawPath(t);
}

void DriveCard::paintUsageRing(QPainter& p, const QRectF& ring, int percent, const QColor& color) const {
    const QRectF arc = ring.adjusted(4, 4, -4, -4);   // r = 18
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(Theme::UsageTrack, 5));
    p.drawEllipse(arc);
    if (percent > 0) {
        p.setPen(QPen(color, 5, Qt::SolidLine, Qt::RoundCap));
        p.drawArc(arc, 90 * 16, -static_cast<int>(std::lround(percent / 100.0 * 360 * 16)));
    }
    p.setFont(Theme::font(11, QFont::DemiBold));
    p.setPen(Theme::Text);
    p.drawText(ring, Qt::AlignCenter, QString::number(percent) + u'%');
}

void DriveCard::paintName(QPainter& p, double x, double top, double width) const {
    const QFont nameFont = Theme::font(14, QFont::DemiBold);
    p.setFont(nameFont);
    p.setPen(Theme::Text);
    p.drawText(QRectF(x, top - 1, width, 19), Qt::AlignLeft | Qt::AlignVCenter,
               QFontMetricsF(nameFont).elidedText(m_volume.name, Qt::ElideRight, width));
    const QFont metaFont = Theme::font(12);
    p.setFont(metaFont);
    p.setPen(Theme::TextDim);
    const QString meta = m_volume.fileSystem.isEmpty()
        ? kindLabel(m_volume.kind)
        : m_volume.fileSystem + QStringLiteral(" · ") + kindLabel(m_volume.kind);
    p.drawText(QRectF(x, top + 19, width, 17), Qt::AlignLeft | Qt::AlignVCenter,
               QFontMetricsF(metaFont).elidedText(meta, Qt::ElideRight, width));
}

void DriveCard::paintUsageBar(QPainter& p, const QRectF& bar, int percent, const QColor& color) const {
    p.setPen(Qt::NoPen);
    p.setBrush(Theme::Track);
    p.drawRoundedRect(bar, 2.5, 2.5);
    if (percent > 0) {
        p.setBrush(color);
        p.drawRoundedRect(QRectF(bar.left(), bar.top(), std::max(5.0, bar.width() * percent / 100.0), 5), 2.5,
                          2.5);
    }
}

void DriveCard::paintFreeRow(QPainter& p, const QRectF& row, bool almostFull) const {
    auto& s = Strings::instance();
    double noteW = 0;
    if (almostFull) {
        const QString note = s.t("drives.almost_full");
        const QFont noteFont = Theme::font(12);
        p.setFont(noteFont);
        p.setPen(Theme::Warn);
        noteW = QFontMetricsF(noteFont).horizontalAdvance(note);
        p.drawText(row, Qt::AlignRight | Qt::AlignVCenter, note);
    }

    // The free space in bold, inside the translated sentence.
    const QString tmpl = s.t("drives.free_of", {{"total", formatSize(m_volume.total)}});
    const qsizetype at = tmpl.indexOf(QStringLiteral("{free}"));
    const QString before = at >= 0 ? tmpl.left(at) : QString();
    const QString after = at >= 0 ? tmpl.mid(at + 6) : tmpl;
    const QFont plain = Theme::font(12);
    const QFont bold = Theme::font(12, QFont::DemiBold);
    double x = row.left();
    const double maxX = row.right() - (noteW > 0 ? noteW + 8 : 0);
    auto run = [&](const QString& t, const QFont& f, const QColor& c) {
        if (t.isEmpty() || x >= maxX) return;
        p.setFont(f);
        p.setPen(c);
        const QFontMetricsF fm(f);
        const QString shown = fm.elidedText(t, Qt::ElideRight, maxX - x);
        p.drawText(QRectF(x, row.top(), maxX - x, row.height()), Qt::AlignLeft | Qt::AlignVCenter, shown);
        x += fm.horizontalAdvance(shown);
    };
    run(before, plain, Theme::TextSoft);
    run(formatSize(m_volume.free), bold, Theme::TextStrong);
    run(after, plain, Theme::TextSoft);
}
