#pragma once

#include <QString>
#include <QVector>
#include "app_types.h"

struct TopFileEntry {
    QString path;
    QString name;
    qint64 size = 0;
};

struct ScanProgress {
    QString jobId;
    ScanPhase phase = ScanPhase::Scanning;
    int itemsProcessed = 0;
    qint64 bytesAccounted = 0;
    qint64 estimatedTotalBytes = -1; // -1 means unknown
    double percent = -1.0;           // -1 means unknown
    QString currentPath;
    QVector<TopFileEntry> topFiles;
};

Q_DECLARE_METATYPE(ScanProgress)
