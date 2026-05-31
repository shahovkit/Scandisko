#pragma once

#include <QColor>
#include <QDir>
#include <QString>
#include <QHash>
#include "models/app_types.h"

struct ScanNode;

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
QString displayName(const ScanNode* node);

// Group small items
struct GroupResult {
    QVector<ScanNode*> significant;
    ScanNode* smallGroup = nullptr; // owned by caller if non-null
};

GroupResult groupSmallItems(const QVector<ScanNode*>& children, qint64 parentSize,
                            double threshold = 0.01);

inline const QString smallItemsSuffix = QDir::separator() + QStringLiteral("[ Small Items ]");
