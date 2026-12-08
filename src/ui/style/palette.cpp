#include "ui/style/palette.h"
#include "core/file_types.h"
#include "i18n/strings.h"

QColor keyColor(ColorKey key) {
    switch (key) {
    case ColorKey::Folder: return QColor(0x8B, 0x9B, 0xFF);
    case ColorKey::Video: return QColor(0xC0, 0x7B, 0xFF);
    case ColorKey::Image: return QColor(0x2D, 0xD4, 0xBF);
    case ColorKey::Audio: return QColor(0xFF, 0x6F, 0x91);
    case ColorKey::Archive: return QColor(0xFF, 0x8A, 0x5B);
    case ColorKey::Document: return QColor(0xF2, 0xD4, 0x5C);
    case ColorKey::Code: return QColor(0x22, 0xD3, 0xEE);
    case ColorKey::Executable: return QColor(0x8B, 0xE0, 0x4E);
    case ColorKey::Database: return QColor(0xF0, 0xAB, 0xFC);
    case ColorKey::Font: return QColor(0xFF, 0xC9, 0xA8);
    case ColorKey::Other: return QColor(0x9A, 0xA3, 0xB8);
    case ColorKey::Inaccessible: return QColor(0xF5, 0xB8, 0x68);
    case ColorKey::Free: return QColor(0x2A, 0x33, 0x44);
    case ColorKey::Count: break;
    }
    return QColor(0x9A, 0xA3, 0xB8);
}

QString keyLabel(ColorKey key) {
    static const char* keys[] = {
        "legend.folders",  "legend.video",        "legend.image",      "legend.audio",    "legend.archive",
        "legend.document", "legend.code",         "legend.executable", "legend.database", "legend.font",
        "legend.other",    "legend.inaccessible", "legend.free",
    };
    const int i = static_cast<int>(key);
    if (i < 0 || i >= static_cast<int>(ColorKey::Count)) return {};
    return Strings::instance().t(keys[i]);
}
