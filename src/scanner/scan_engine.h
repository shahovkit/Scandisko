#pragma once

#include "core/scan_progress.h"
#include "core/scan_tree.h"
#include <QAtomicInt>
#include <QString>
#include <QStringList>
#include <QThread>

struct ScanTarget;
struct ScanCounters;

class ScanEngine : public QThread {
    Q_OBJECT

public:
    // Several paths are scanned into one tree under an unnamed root.
    explicit ScanEngine(const QStringList& targetPaths, const QString& jobId, QObject* parent = nullptr);
    ~ScanEngine() override;

    void cancel();
#ifdef SCANDISKO_DEV_TOOLS
    // Developer tool: once listed, the scan waits for cancel() instead of
    // completing, to keep the scan screen and its music playing. Set before start().
    void setEndless(bool on) { m_endless = on; }
#endif

signals:
    void progressUpdated(ScanProgress progress);
    void scanCompleted(ScanTree* tree); // ownership transferred to receiver
    void scanError(const QString& message);

protected:
    void run() override;

private:
    // Lists `target`'s folders into `tree`. False if the scan was cancelled.
    bool listTarget(ScanTarget& target, ScanTree& tree, ScanCounters& counters);
    // Sends the progress so far, at most every ProgressIntervalMs.
    void reportProgress(ScanCounters& counters);

    QStringList m_targetPaths;
    QString m_jobId;
#ifdef SCANDISKO_DEV_TOOLS
    bool m_endless = false;
#endif
    QAtomicInt m_cancelled{0};
};
