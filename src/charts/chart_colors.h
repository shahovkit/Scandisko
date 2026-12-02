#pragma once

#include <QColor>
#include <QDir>
#include <QString>
#include <QVector>
#include "models/app_types.h"
#include "models/scan_tree.h"

// What a chart block is colored by: folders share one color, files by type,
// plus the two special root entries.
enum class ColorKey {
    Folder, Video, Image, Audio, Archive, Document, Code, Executable, Database, Font, Other,
    Inaccessible, Free,
    Count
};

// File extension -> key (Other when unknown).
ColorKey fileColorKey(const QString& name);
ColorKey colorKey(ScanNodeKind kind, const QString& name);

// Base color of a key ("Aurora" palette of the design).
QColor keyColor(ColorKey key);

// Legend label (translated).
QString keyLabel(ColorKey key);

// Size text in the design's style: "438 GB", "4.2 GB", "300 MB".
QString formatSize(qint64 bytes);
QString displayName(const QString& name, ScanNodeKind kind);

// A node's size in the given mode.
inline qint64 nodeValue(const ScanTree& tree, NodeIndex idx, SizeMode mode) {
    return mode == SizeMode::OnDisk ? tree.size(idx) : tree.logicalSize(idx);
}

// Group small items
struct SmallGroupInfo {
    QString name;
    ScanNodeKind kind = ScanNodeKind::File;
    qint64 size = 0;          // on disk
    qint64 logicalSize = 0;   // real size
    int count = 0;
};

struct GroupResult {
    QVector<NodeIndex> significant;
    SmallGroupInfo smallGroup;
    bool hasSmallGroup = false;
};

// Splits `parent`'s children into those at least `threshold` of `referenceSize`
// (measured in `mode`) and a group of the rest.
GroupResult groupSmallItems(const ScanTree& tree, NodeIndex parent, qint64 referenceSize,
                            double threshold, SizeMode mode);

inline const QString smallItemsSuffix = QDir::separator() + QStringLiteral("[ Small Items ]");
