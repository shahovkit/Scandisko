#pragma once

#include "core/app_types.h"
#include <QMetaType>
#include <QString>

struct ScanProgress {
    QString jobId;
    ScanPhase phase = ScanPhase::Scanning;
    int itemsProcessed = 0;
    qint64 bytesAccounted = 0;
    qint64 estimatedTotalBytes = -1; // -1 means unknown
    double percent = -1.0;           // -1 means unknown
    QString currentPath;
};

Q_DECLARE_METATYPE(ScanProgress)
