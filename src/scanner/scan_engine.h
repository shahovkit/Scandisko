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
    // TEMPORARY `endless`: once listed, the scan waits for cancel() instead of
    // completing, to keep the scan screen and its music playing.
    explicit ScanEngine(const QStringList& targetPaths, const QString& jobId, bool endless = false,
                        QObject* parent = nullptr);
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
    bool m_endless = false;
    QAtomicInt m_cancelled{0};
};
