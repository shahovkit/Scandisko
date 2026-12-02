#pragma once

#include <QColor>
#include <QFont>
#include <QString>

// Colors and type of the "Obsidian Compact" design. One place, so pages and
// painted widgets agree.
namespace Theme {

// Surfaces
inline const QColor Window      {0x0B, 0x0E, 0x14};   // page background
inline const QColor Bar         {0x09, 0x0C, 0x11};   // toolbars / status bar
inline const QColor BarBorder   {0x1A, 0x20, 0x2B};
inline const QColor Card        {0x0F, 0x13, 0x1B};
inline const QColor CardHover   {0x12, 0x17, 0x22};
inline const QColor CardOn      {0x12, 0x18, 0x27};
inline const QColor CardBorder  {0x1E, 0x25, 0x33};
inline const QColor CardBorderHover {0x33, 0x40, 0x57};
inline const QColor Panel       {0x0F, 0x13, 0x1B};
inline const QColor PanelBorder {0x1C, 0x22, 0x30};
inline const QColor Divider     {0x2A, 0x32, 0x42};
inline const QColor HoverFill   {0x1A, 0x20, 0x30};
inline const QColor Track       {0x1A, 0x20, 0x30};

// Text
inline const QColor Text        {0xE6, 0xEA, 0xF2};
inline const QColor TextStrong  {0xFF, 0xFF, 0xFF};
inline const QColor TextMuted   {0x9A, 0xA4, 0xB5};
inline const QColor TextDim     {0x8E, 0x98, 0xAA};
inline const QColor TextFaint   {0x85, 0x90, 0xA3};
inline const QColor TextSoft    {0xC9, 0xD0, 0xDC};

// Accents
inline const QColor Accent      {0x8B, 0x9B, 0xFF};   // periwinkle
inline const QColor OnAccent    {0x0A, 0x0D, 0x12};
inline const QColor Warn        {0xF5, 0xB8, 0x68};
inline const QColor WarnDark    {0xB9, 0x80, 0x2F};
inline const QColor Ok          {0x7F, 0xD8, 0xB5};
inline const QColor Danger      {0xFF, 0x9E, 0xA3};

inline QString css(const QColor& c) { return c.name(QColor::HexRgb); }

inline QFont font(int pixelSize, QFont::Weight weight = QFont::Normal) {
    QFont f;
    f.setPixelSize(pixelSize);
    f.setWeight(weight);
    return f;
}

inline QFont monoFont(int pixelSize) {
    QFont f(QStringLiteral("Cascadia Mono"));
    f.setStyleHint(QFont::Monospace);
    f.setFamilies({QStringLiteral("Cascadia Mono"), QStringLiteral("Consolas"),
                   QStringLiteral("Menlo"), QStringLiteral("DejaVu Sans Mono")});
    f.setPixelSize(pixelSize);
    return f;
}

// Blend `a` toward `b` by t (0..1).
inline QColor blend(const QColor& a, const QColor& b, double t) {
    return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t,
                            a.greenF() + (b.greenF() - a.greenF()) * t,
                            a.blueF() + (b.blueF() - a.blueF()) * t);
}

// Application-wide palette and stylesheet (dialogs, menus, scroll bars, buttons).
void apply();

} // namespace Theme
