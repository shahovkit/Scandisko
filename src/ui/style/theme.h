#pragma once

#include <QColor>
#include <QFont>
#include <QString>

// Colors and type of the "Obsidian Compact" design. Every color the app draws
// or puts in a stylesheet is named here (file-type colors: palette.h), so
// pages and painted widgets agree. The disco ball is artwork and keeps its own.
namespace Theme {

// Surfaces
inline const QColor Window{0x0B, 0x0E, 0x14};   // page background
inline const QColor Bar{0x09, 0x0C, 0x11};      // toolbars / status bar
inline const QColor BarBorder{0x1A, 0x20, 0x2B};
inline const QColor Separator{0x2A, 0x32, 0x42};   // thin upright line between toolbar groups
inline const QColor Card{0x0F, 0x13, 0x1B};
inline const QColor CardHover{0x12, 0x17, 0x22};
inline const QColor CardOn{0x12, 0x18, 0x27};
inline const QColor CardBorder{0x1E, 0x25, 0x33};
inline const QColor CardBorderHover{0x33, 0x40, 0x57};
inline const QColor PanelBorder{0x1C, 0x22, 0x30};   // the scan page's path and stats
inline const QColor HoverFill{0x1A, 0x20, 0x30};
inline const QColor Track{0x1A, 0x20, 0x30};

// Text
inline const QColor Text{0xE6, 0xEA, 0xF2};
inline const QColor TextStrong{0xFF, 0xFF, 0xFF};
inline const QColor TextBright{0xF1, 0xF4, 0xF9};
inline const QColor TextSecondary{0xAE, 0xB7, 0xC6};
inline const QColor TextMuted{0x9A, 0xA4, 0xB5};
inline const QColor TextDim{0x8E, 0x98, 0xAA};
inline const QColor TextFaint{0x85, 0x90, 0xA3};
inline const QColor TextSoft{0xC9, 0xD0, 0xDC};

// Accents
inline const QColor Accent{0x8B, 0x9B, 0xFF};   // periwinkle
inline const QColor OnAccent{0x0A, 0x0D, 0x12};
inline const QColor Warn{0xF5, 0xB8, 0x68};
inline const QColor WarnText{0xF5, 0xD7, 0xA6};   // on a warn button
inline const QColor Ok{0x7F, 0xD8, 0xB5};
inline const QColor Danger{0xFF, 0x9E, 0xA3};

// Notes on the drives page: the scan error and the protected-folders note.
inline const QColor ErrorText{0xFF, 0xB3, 0xB7};
inline const QColor ErrorFill{0x1E, 0x12, 0x15};
inline const QColor ErrorBorder{0x4A, 0x2A, 0x30};
inline const QColor NoteText{0xD9, 0xCD, 0xB6};
inline const QColor NoteFill{0x15, 0x13, 0x0E};
inline const QColor NoteBorder{0x3A, 0x30, 0x20};

// Controls
inline const QColor IconDisabled{0x3E, 0x46, 0x57};
inline const QColor Chevron{0x6B, 0x75, 0x89};
inline const QColor CrumbChevron{0x4A, 0x54, 0x68};
inline const QColor CrumbHover{0x1A, 0x21, 0x30};
inline const QColor SegmentFill{0x10, 0x14, 0x1D};   // the Size / On disk switch
inline const QColor SegmentBorder{0x22, 0x29, 0x37};
inline const QColor SegmentOn{0x23, 0x2B, 0x3B};
inline const QColor ProgressTrack{0x14, 0x19, 0x25};

// The chart's item menu (Qt's own menus: the stylesheet in apply())
inline const QColor MenuBg{0x14, 0x19, 0x23};
inline const QColor MenuBorder{0x2A, 0x32, 0x42};
inline const QColor MenuDivider{0x22, 0x29, 0x37};
inline const QColor MenuRowHover{0x1F, 0x26, 0x35};
inline const QColor MenuDangerHover{0x2A, 0x1A, 0x1F};

// Drive cards and the folder button
inline const QColor TileFill{0x17, 0x1D, 0x29};   // the drive icon's square
inline const QColor TileBorder{0x22, 0x2A, 0x3A};
inline const QColor TileIcon{0xC3, 0xCA, 0xD7};
inline const QColor FolderTile{0x13, 0x18, 0x24};
inline const QColor PickRing{0x3A, 0x44, 0x58};   // a card's empty pick mark
inline const QColor PickRingHover{0x5A, 0x66, 0x80};
inline const QColor UsageTrack{0x1C, 0x22, 0x31};
inline const QColor DashBorder{0x2E, 0x37, 0x48};
inline const QColor DashBorderHover{0x4A, 0x56, 0x70};

// The chart and the scan dial
inline const QColor TickMinor{0x22, 0x2A, 0x38};
inline const QColor TickMajor{0x3A, 0x44, 0x58};
inline const QColor CenterTop{0x15, 0x1A, 0x25};   // the center disc's gradient
inline const QColor CenterBottom{0x0D, 0x11, 0x18};
inline const QColor CenterRim{0x1E, 0x25, 0x33};
inline const QColor LabelHalo{0x05, 0x07, 0x0B};   // round a block's name
inline const QColor RayShade{0x0B, 0x0F, 0x18};    // a lit block's outer edge
// Stripes of the free-space and [Inaccessible] blocks, on the chart and in
// its legend (whose free stripes are lighter).
inline const QColor FreeStripeBase{0x13, 0x18, 0x22};
inline const QColor FreeStripe{0x24, 0x2C, 0x3C};
inline const QColor FreeSwatchStripe{0x2A, 0x33, 0x44};
inline const QColor InaccessibleStripe{0xB9, 0x80, 0x2F};

// Windows 11's caption buttons in dark mode.
inline const QColor CaptionHover{255, 255, 255, 15};
inline const QColor CaptionPress{255, 255, 255, 10};
inline const QColor CaptionCloseHover{0xC4, 0x2B, 0x1C};
inline const QColor CaptionClosePress{0xC4, 0x2B, 0x1C, 230};
inline const QColor CaptionGlyphInactive{0x5A, 0x63, 0x75};
inline const QColor CaptionGlyphDisabled{0x3A, 0x44, 0x58};

inline QString css(const QColor& c) {
    return c.name(QColor::HexRgb);
}

// `c` with alpha `alpha` (0..255).
inline QColor withAlpha(QColor c, int alpha) {
    c.setAlpha(alpha);
    return c;
}

inline QFont font(int pixelSize, QFont::Weight weight = QFont::Normal) {
    QFont f;
    f.setPixelSize(pixelSize);
    f.setWeight(weight);
    return f;
}

inline QFont monoFont(int pixelSize) {
    QFont f(QStringLiteral("Cascadia Mono"));
    f.setStyleHint(QFont::Monospace);
    f.setFamilies({QStringLiteral("Cascadia Mono"), QStringLiteral("Consolas"), QStringLiteral("Menlo"),
                   QStringLiteral("DejaVu Sans Mono")});
    f.setPixelSize(pixelSize);
    return f;
}

// Blend `a` toward `b` by t (0..1).
inline QColor blend(const QColor& a, const QColor& b, double t) {
    const auto mix = [t](float from, float to) { return static_cast<float>(from + (to - from) * t); };
    return QColor::fromRgbF(mix(a.redF(), b.redF()), mix(a.greenF(), b.greenF()), mix(a.blueF(), b.blueF()));
}

// Stylesheet of a toolbar or status bar (a QFrame named "bar"), with its
// border line on the top or bottom edge.
QString barStyle(bool borderOnTop);

// Stylesheet that sets only the text color ("color: #rrggbb;").
QString textStyle(const QColor& color);

// Application-wide palette and stylesheet (dialogs, menus, scroll bars, buttons).
void apply();

} // namespace Theme
