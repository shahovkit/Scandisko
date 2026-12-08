#include "chart_colors.h"
#include "i18n/strings.h"
#include "models/app_types.h"
#include "models/scan_tree.h"
#include <QHash>
#include <algorithm>
#include <cmath>
#include <initializer_list>

static const QHash<QString, ColorKey>& extKeyMap() {
    static QHash<QString, ColorKey> map;
    if (map.isEmpty()) {
        auto addAll = [&](ColorKey key, std::initializer_list<const char*> exts) {
            for (auto e : exts) map[QString::fromLatin1(e)] = key;
        };
        addAll(ColorKey::Video,
               {"mp4", "mkv", "avi", "mov", "wmv", "flv", "webm", "mpg", "mpeg", "m4v", "ts"});
        addAll(ColorKey::Image,
               {"jpg", "jpeg", "png", "gif", "bmp", "svg", "webp", "ico", "tiff", "tif", "psd", "raw", "heic",
                "avif"});
        addAll(ColorKey::Audio,
               {"mp3", "flac", "wav", "aac", "ogg", "wma", "m4a", "opus", "aiff", "mid", "midi"});
        addAll(ColorKey::Archive,
               {"zip", "tar", "gz", "7z", "rar", "bz2", "xz", "zst", "cab", "iso", "dmg", "tgz", "vhdx",
                "vhd", "vmdk", "wim", "esd"});
        addAll(ColorKey::Document,
               {"pdf", "doc", "docx", "xls", "xlsx", "ppt", "pptx", "odt", "ods", "odp", "txt", "rtf", "csv",
                "epub"});
        addAll(ColorKey::Code,
               {"js",  "ts",  "py",   "java", "cpp",  "c",   "h",    "cs",     "go",    "rs",
                "rb",  "php", "html", "css",  "json", "xml", "yaml", "yml",    "toml",  "tsx",
                "jsx", "sh",  "bat",  "ps1",  "sql",  "md",  "vue",  "svelte", "swift", "kt"});
        addAll(ColorKey::Executable, {"exe", "dll", "so", "dylib", "msi", "app", "com", "sys", "drv"});
        addAll(ColorKey::Database, {"db", "sqlite", "sqlite3", "mdb", "accdb", "dbf"});
        addAll(ColorKey::Font, {"ttf", "otf", "woff", "woff2", "eot"});
    }
    return map;
}

ColorKey fileColorKey(const QString& name) {
    // Windows memory files (paging, hibernation, app swap) end in .sys like
    // drivers do, but they hold no code.
    static const QStringList memoryFiles = {
        QStringLiteral("pagefile.sys"),
        QStringLiteral("hiberfil.sys"),
        QStringLiteral("swapfile.sys"),
    };
    if (memoryFiles.contains(name, Qt::CaseInsensitive)) return ColorKey::Other;

    const qsizetype dot = name.lastIndexOf(u'.');
    if (dot <= 0) return ColorKey::Other;
    return extKeyMap().value(name.mid(dot + 1).toLower(), ColorKey::Other);
}

ColorKey colorKey(ScanNodeKind kind, const QString& name) {
    switch (kind) {
    case ScanNodeKind::Directory: return ColorKey::Folder;
    case ScanNodeKind::FreeSpace: return ColorKey::Free;
    case ScanNodeKind::Inaccessible: return ColorKey::Inaccessible;
    case ScanNodeKind::File: break;
    }
    return fileColorKey(name);
}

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

QString formatSize(qint64 bytes) {
    if (bytes <= 0) return QStringLiteral("0 B");
    static const char* units[] = {"B", "KB", "MB", "GB", "TB", "PB"};
    int i = static_cast<int>(std::floor(std::log(static_cast<double>(bytes)) / std::log(1024.0)));
    i = std::clamp(i, 0, 5);
    double value = static_cast<double>(bytes) / std::pow(1024.0, i);
    if (i == 0) return QString::number(bytes) + QStringLiteral(" B");
    // Rounding can carry into the next unit ("1024 MB" -> "1.0 GB").
    if (value >= 1023.5 && i < 5) {
        value /= 1024.0;
        ++i;
    }
    const int decimals = value >= 100 ? 0 : 1;
    return QString::number(value, 'f', decimals) + u' ' + QLatin1String(units[i]);
}

QString displayName(const QString& name, ScanNodeKind kind) {
    return kind == ScanNodeKind::Directory ? name + u'/' : name;
}

GroupResult groupSmallItems(const ScanTree& tree, NodeIndex parent, qint64 referenceSize, double threshold,
                            SizeMode mode) {
    GroupResult result;
    if (referenceSize <= 0 || threshold <= 0) {
        for (NodeIndex c = tree.firstChild(parent); c != NoNode; c = tree.nextSibling(c))
            result.significant.append(c);
        return result;
    }

    QVector<NodeIndex> smallItems;
    qint64 smallTotal = 0;
    qint64 smallLogicalTotal = 0;

    for (NodeIndex c = tree.firstChild(parent); c != NoNode; c = tree.nextSibling(c)) {
        const qint64 v = nodeValue(tree, c, mode);
        if (static_cast<double>(v) / referenceSize < threshold) {
            smallItems.append(c);
            smallTotal += tree.size(c);
            smallLogicalTotal += tree.logicalSize(c);
        } else {
            result.significant.append(c);
        }
    }

    if (smallItems.size() > 1 && (smallTotal > 0 || smallLogicalTotal > 0)) {
        result.smallGroup.name =
            Strings::instance().t("chart.small_items", {{"count", QString::number(smallItems.size())}});
        result.smallGroup.kind = ScanNodeKind::File;
        result.smallGroup.size = smallTotal;
        result.smallGroup.logicalSize = smallLogicalTotal;
        result.smallGroup.count = static_cast<int>(smallItems.size());
        result.hasSmallGroup = true;
    } else if (smallItems.size() == 1) {
        result.significant.append(smallItems[0]);
    }

    return result;
}
