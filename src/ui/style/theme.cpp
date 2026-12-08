#include "ui/style/theme.h"
#include <QApplication>
#include <QPalette>
#include <QStyleFactory>

namespace Theme {

QString barStyle(bool borderOnTop) {
    return QStringLiteral("QFrame#bar { background: %1; border: 0; border-%2: 1px solid %3; }")
        .arg(css(Bar), borderOnTop ? QStringLiteral("top") : QStringLiteral("bottom"), css(BarBorder));
}

QString textStyle(const QColor& color) {
    return QStringLiteral("color: %1;").arg(css(color));
}

void apply() {
    QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));

    QFont base = QApplication::font();
#ifdef Q_OS_WIN
    base.setFamilies({QStringLiteral("Segoe UI Variable Text"), QStringLiteral("Segoe UI")});
#endif
    base.setPixelSize(13);
    QApplication::setFont(base);

    QPalette p;
    p.setColor(QPalette::Window, Window);
    p.setColor(QPalette::WindowText, Text);
    p.setColor(QPalette::Base, Card);
    p.setColor(QPalette::AlternateBase, Bar);
    p.setColor(QPalette::Text, Text);
    p.setColor(QPalette::PlaceholderText, TextDim);
    p.setColor(QPalette::Button, QColor(0x14, 0x1A, 0x25));
    p.setColor(QPalette::ButtonText, Text);
    p.setColor(QPalette::BrightText, TextStrong);
    p.setColor(QPalette::Highlight, Accent);
    p.setColor(QPalette::HighlightedText, OnAccent);
    p.setColor(QPalette::ToolTipBase, QColor(0x14, 0x19, 0x23));
    p.setColor(QPalette::ToolTipText, Text);
    p.setColor(QPalette::Link, QColor(0xAE, 0xB9, 0xFF));
    p.setColor(QPalette::Light, QColor(0x2A, 0x32, 0x42));
    p.setColor(QPalette::Midlight, QColor(0x22, 0x29, 0x37));
    p.setColor(QPalette::Mid, QColor(0x1E, 0x25, 0x33));
    p.setColor(QPalette::Dark, Bar);
    p.setColor(QPalette::Shadow, QColor(0, 0, 0));
    for (auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
        p.setColor(QPalette::Disabled, role, QColor(0x5A, 0x63, 0x75));
    QApplication::setPalette(p);

    qApp->setStyleSheet(QStringLiteral(R"(
QPushButton {
    background: #141A25; color: #E6EAF2; border: 1px solid #2A3242;
    border-radius: 7px; padding: 0 12px; min-height: 28px; font-weight: 600;
}
QPushButton:hover { background: #1B2231; border-color: #3A4458; }
QPushButton:pressed { background: #10151E; }
QPushButton:disabled { color: #5A6375; border-color: #1E2533; }
QPushButton:focus { outline: none; }
QPushButton[compact="true"] { min-height: 0; padding: 0 10px; border-radius: 6px; }
QPushButton[kind="primary"] {
    background: #8B9BFF; color: #0A0D12; border: 0; font-weight: 700;
}
QPushButton[kind="primary"]:hover { background: #9DABFF; }
QPushButton[kind="primary"]:pressed { background: #7B8BEE; }
QPushButton[kind="primary"]:disabled { background: #2A3242; color: #5A6375; }
QPushButton[kind="warn"] {
    background: #1E1910; color: #F5D7A6; border: 1px solid #4A3D24;
}
QPushButton[kind="warn"]:hover { background: #2A2214; border-color: #6A5530; color: #FFE6BF; }
QPushButton[kind="danger"] { background: #3A1A1F; color: #FFB3B7; border: 1px solid #5A2A30; }
QPushButton[kind="danger"]:hover { background: #4A2027; }

QToolTip {
    background: #141923; color: #E6EAF2; border: 1px solid #2A3242;
    border-radius: 6px; padding: 4px 8px;
}

QScrollArea { background: transparent; border: none; }
QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
QScrollBar::handle:vertical { background: #2A3242; border-radius: 3px; min-height: 30px; }
QScrollBar::handle:vertical:hover { background: #3A4458; }
QScrollBar::add-line, QScrollBar::sub-line { height: 0; width: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }

QRadioButton, QCheckBox { spacing: 8px; }

QMenu {
    background: #141923; border: 1px solid #2A3242; border-radius: 10px; padding: 5px;
}
QMenu::item { padding: 7px 14px; border-radius: 6px; color: #E6EAF2; }
QMenu::item:selected { background: #1F2635; }
QMenu::separator { height: 1px; background: #222937; margin: 4px 0; }
)"));
}

} // namespace Theme
