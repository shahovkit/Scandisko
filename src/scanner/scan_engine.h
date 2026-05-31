#pragma once

#include <QThread>
#include <QAtomicInt>
#include <QString>
#include "models/scan_node.h"
#include "models/scan_progress.h"

class ScanEngine : public QThread {
    Q_OBJECT

public:
    explicit ScanEngine(const QString& targetPath, const QString& jobId, QObject* parent = nullptr);
    ~ScanEngine() override;

    void cancel();

signals:
    void progressUpdated(ScanProgress progress);
    void scanCompleted(ScanNode* root); // ownership transferred to receiver
    void scanError(const QString& message);

protected:
    void run() override;

private:
    QString m_targetPath;
    QString m_jobId;
    QAtomicInt m_cancelled{0};

    void insertTopFile(QVector<TopFileEntry>& topFiles, const TopFileEntry& entry) const;
};
