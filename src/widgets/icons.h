#pragma once

#include <QAbstractButton>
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

// Flat square icon button: muted icon, lit with a rounded fill on hover.
class IconButton : public QAbstractButton {
    Q_OBJECT
public:
    explicit IconButton(Icon icon, int side = 30, int iconSize = 15, QWidget* parent = nullptr);
    QSize sizeHint() const override { return {m_side, m_side}; }

protected:
    void paintEvent(QPaintEvent*) override;
    void enterEvent(QEnterEvent*) override;
    void leaveEvent(QEvent*) override;

private:
    Icon m_icon;
    int m_side;
    int m_iconSize;
    bool m_hover = false;
};

// The app mark plus "Scandisko" word, as in every toolbar.
class LogoMark : public QWidget {
    Q_OBJECT
public:
    explicit LogoMark(bool withName, QWidget* parent = nullptr);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent*) override;

private:
    bool m_withName;
};
