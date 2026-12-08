#pragma once

#include <QColor>
#include <QIcon>
#include <QRectF>
#include <cstdint>

class QPainter;

// Stroke icons from the design, drawn with QPainter on a 24x24 grid (no SVG
// module needed).
enum class Icon : std::uint8_t {
    Logo,
    Settings,
    Back,
    Home,
    Rescan,
    Plus,
    ChevronRight,
    Drive,
    Folder,
    Search,
    Shield,
    ShieldAlert,
    External,
    Copy,
    Trash,
    TrashX,
};

namespace Icons {

// Draw `icon` filling `rect`. `stroke` is in grid units (24 = rect width).
void paint(QPainter& p, Icon icon, const QRectF& rect, const QColor& color, double stroke = 1.9);

// A QIcon rendered at 1x and 2x for buttons with text.
QIcon make(Icon icon, const QColor& color, int size, double stroke = 1.9);

} // namespace Icons
