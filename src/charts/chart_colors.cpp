#include "chart_colors.h"
#include <cmath>
#include <algorithm>

QColor kindColor(ScanNodeKind kind) {
    switch (kind) {
    case ScanNodeKind::Directory:    return QColor(0x5B, 0x8F, 0xF9);
    case ScanNodeKind::File:         return QColor(0x5A, 0xD8, 0xA6);
    case ScanNodeKind::FreeSpace:    return QColor(0x4A, 0x4A, 0x4A);
    case ScanNodeKind::Inaccessible: return QColor(0xF6, 0xBD, 0x16);
    }
    return QColor(0x88, 0x88, 0x88);
}

struct CategoryHSL { double h; double s; };

static const QHash<FileCategory, CategoryHSL>& categoryHSLMap() {
    static const QHash<FileCategory, CategoryHSL> map = {
        {FileCategory::Video,      {270, 70}},
        {FileCategory::Image,      {160, 65}},
        {FileCategory::Audio,      {35,  80}},
        {FileCategory::Archive,    {0,   70}},
        {FileCategory::Document,   {215, 70}},
        {FileCategory::Code,       {185, 75}},
        {FileCategory::Executable, {330, 65}},
        {FileCategory::Database,   {245, 60}},
        {FileCategory::Font,       {50,  45}},
        {FileCategory::Other,      {220, 15}},
        {FileCategory::Directory,  {215, 25}},
    };
    return map;
}

static const QHash<QString, FileCategory>& extCategoryMap() {
    static QHash<QString, FileCategory> map;
    if (map.isEmpty()) {
        auto addAll = [&](FileCategory cat, std::initializer_list<const char*> exts) {
            for (auto e : exts) map[QString::fromLatin1(e)] = cat;
        };
        addAll(FileCategory::Video,      {"mp4","mkv","avi","mov","wmv","flv","webm","mpg","mpeg","m4v","ts"});
        addAll(FileCategory::Image,      {"jpg","jpeg","png","gif","bmp","svg","webp","ico","tiff","tif","psd","raw","heic","avif"});
        addAll(FileCategory::Audio,      {"mp3","flac","wav","aac","ogg","wma","m4a","opus","aiff","mid","midi"});
        addAll(FileCategory::Archive,    {"zip","tar","gz","7z","rar","bz2","xz","zst","cab","iso","dmg","tgz"});
        addAll(FileCategory::Document,   {"pdf","doc","docx","xls","xlsx","ppt","pptx","odt","ods","odp","txt","rtf","csv","epub"});
        addAll(FileCategory::Code,       {"js","ts","py","java","cpp","c","h","cs","go","rs","rb","php","html","css","json","xml","yaml","yml","toml","tsx","jsx","sh","bat","ps1","sql","md","vue","svelte","swift","kt"});
        addAll(FileCategory::Executable, {"exe","dll","so","dylib","bin","msi","app","com","sys","drv"});
        addAll(FileCategory::Database,   {"db","sqlite","sqlite3","mdb","accdb","dbf"});
        addAll(FileCategory::Font,       {"ttf","otf","woff","woff2","eot"});
    }
    return map;
}

FileCategory getFileCategory(const QString& name) {
    int dot = name.lastIndexOf('.');
    if (dot <= 0) return FileCategory::Other;
    QString ext = name.mid(dot + 1).toLower();
    return extCategoryMap().value(ext, FileCategory::Other);
}

QColor hslToColor(double h, double s, double l) {
    return QColor::fromHslF(h / 360.0, s / 100.0, l / 100.0);
}

QColor getCategoryColor(ScanNodeKind kind, const QString& name, int depth) {
    if (kind == ScanNodeKind::FreeSpace) return kindColor(ScanNodeKind::FreeSpace);
    if (kind == ScanNodeKind::Inaccessible) return kindColor(ScanNodeKind::Inaccessible);

    FileCategory category = (kind == ScanNodeKind::Directory) ? FileCategory::Directory : getFileCategory(name);
    auto hs = categoryHSLMap().value(category, {220, 15});
    double lightness = std::min(42.0 + depth * 4.0, 72.0);
    return hslToColor(hs.h, hs.s, lightness);
}

QColor getSizeHeatColor(qint64 size, qint64 rootSize) {
    if (rootSize == 0) return QColor(0x88, 0x88, 0x88);
    double logSize = std::log10(static_cast<double>(size) + 1.0);
    double logMax = std::log10(static_cast<double>(rootSize) + 1.0);
    double ratio = std::min(logSize / logMax, 1.0);
    double hue = (1.0 - ratio) * 240.0;
    return hslToColor(hue, 75, 50);
}

QColor getRandomColor(const QString& name, int depth) {
    unsigned int hash = 0;
    for (int i = 0; i < name.length(); i++) {
        hash = ((hash << 5) - hash + name.at(i).unicode()) & 0xFFFFFFFF;
    }
    double hue = static_cast<double>(hash % 360);
    double lightness = std::min(45.0 + depth * 4.0, 72.0);
    return hslToColor(hue, 70, lightness);
}

QColor getNodeColorByMode(ScanNodeKind kind, const QString& name, qint64 size,
                          ColorMode colorMode, int depth, qint64 rootSize) {
    if (kind == ScanNodeKind::FreeSpace) return kindColor(ScanNodeKind::FreeSpace);
    if (kind == ScanNodeKind::Inaccessible) return kindColor(ScanNodeKind::Inaccessible);
    if (colorMode == ColorMode::Category) return getCategoryColor(kind, name, depth);
    if (colorMode == ColorMode::Size) return getSizeHeatColor(size, rootSize);
    return getRandomColor(name, depth);
}

QString formatSize(qint64 bytes) {
    if (bytes == 0) return QStringLiteral("0 B");
    static const char* units[] = {"B", "KB", "MB", "GB", "TB", "PB"};
    const double k = 1024.0;
    int i = static_cast<int>(std::floor(std::log(static_cast<double>(bytes)) / std::log(k)));
    if (i < 0) i = 0;
    if (i > 5) i = 5;
    double value = static_cast<double>(bytes) / std::pow(k, i);
    if (i == 0)
        return QString::number(static_cast<int>(value)) + " B";
    return QString::number(value, 'f', 2) + " " + units[i];
}

QString displayName(const QString& name, ScanNodeKind kind) {
    return kind == ScanNodeKind::Directory ? name + "/" : name;
}

GroupResult groupSmallItems(const ScanTree& tree, NodeIndex parent, qint64 parentSize,
                            double threshold) {
    GroupResult result;
    if (parentSize == 0 || threshold <= 0) {
        NodeIndex child = tree.firstChild(parent);
        while (child != NoNode) {
            result.significant.append(child);
            child = tree.nextSibling(child);
        }
        return result;
    }

    QVector<NodeIndex> smallItems;
    qint64 smallTotal = 0;

    NodeIndex child = tree.firstChild(parent);
    while (child != NoNode) {
        if (static_cast<double>(tree.size(child)) / parentSize < threshold) {
            smallItems.append(child);
            smallTotal += tree.size(child);
        } else {
            result.significant.append(child);
        }
        child = tree.nextSibling(child);
    }

    if (smallItems.size() > 1 && smallTotal > 0) {
        QString label = QString("[%1 small items]").arg(smallItems.size());
        result.smallGroup = {label, ScanNodeKind::File, smallTotal};
        result.hasSmallGroup = true;
    } else if (smallItems.size() == 1) {
        result.significant.append(smallItems[0]);
    }

    return result;
}
