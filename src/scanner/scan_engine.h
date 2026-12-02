#pragma once

#include <QThread>
#include <QAtomicInt>
#include <QString>
#include <QStringList>
#include "models/scan_tree.h"
#include "models/scan_progress.h"

class ScanEngine : public QThread {
    Q_OBJECT

public:
    // Several paths are scanned into one tree under an unnamed root.
    explicit ScanEngine(const QStringList& targetPaths, const QString& jobId, QObject* parent = nullptr);
    ~ScanEngine() override;

    void cancel();

signals:
    void progressUpdated(ScanProgress progress);
    void scanCompleted(ScanTree* tree); // ownership transferred to receiver
    void scanError(const QString& message);

protected:
    void run() override;

private:
    QStringList m_targetPaths;
    QString m_jobId;
    QAtomicInt m_cancelled{0};

    void insertTopFile(QVector<TopFileEntry>& topFiles, const TopFileEntry& entry) const;
};
