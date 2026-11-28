#pragma once

#include <QColor>
#include <QDir>
#include <QString>
#include <QHash>
#include "models/app_types.h"
#include "models/scan_tree.h"

enum class FileCategory {
    Video, Image, Audio, Archive, Document, Code, Executable, Database, Font, Other, Directory
};

// Fixed colors for special node kinds
QColor kindColor(ScanNodeKind kind);

// File extension -> category
FileCategory getFileCategory(const QString& name);

// HSL helper
QColor hslToColor(double h, double s, double l);

// Color modes
QColor getCategoryColor(ScanNodeKind kind, const QString& name, int depth);
QColor getSizeHeatColor(qint64 size, qint64 rootSize);
QColor getRandomColor(const QString& name, int depth);
QColor getNodeColorByMode(ScanNodeKind kind, const QString& name, qint64 size,
                          ColorMode colorMode, int depth, qint64 rootSize);

// Utility
QString formatSize(qint64 bytes);
QString displayName(const QString& name, ScanNodeKind kind);

// Group small items
struct SmallGroupInfo {
    QString name;
    ScanNodeKind kind = ScanNodeKind::File;
    qint64 size = 0;
};

struct GroupResult {
    QVector<NodeIndex> significant;
    SmallGroupInfo smallGroup;
    bool hasSmallGroup = false;
};

GroupResult groupSmallItems(const ScanTree& tree, NodeIndex parent, qint64 parentSize,
                            double threshold = 0.01);

inline const QString smallItemsSuffix = QDir::separator() + QStringLiteral("[ Small Items ]");
