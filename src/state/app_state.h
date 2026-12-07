#pragma once

#include <QObject>
#include <QSet>
#include <QVector>
#include <QString>
#include <QElapsedTimer>
#include "models/app_types.h"
#include "models/scan_tree.h"
#include "models/scan_progress.h"

class ScanEngine;

class AppState : public QObject {
    Q_OBJECT

public:
    explicit AppState(QObject* parent = nullptr);
    ~AppState() override;

    // State accessors
    ScanState scanState() const { return m_scanState; }
    QString scanError() const { return m_scanError; }
    // First scan target; targetPaths() lists all of them (several drives).
    QString targetPath() const { return m_targetPaths.value(0); }
    QStringList targetPaths() const { return m_targetPaths; }
    ScanProgress progress() const { return m_progress; }
    ScanTree* tree() const { return m_tree; }

    ChartType chartType() const { return m_chartType; }
    NodeIndex chartRoot() const { return m_chartRoot; }
    NodeIndex selectedNode() const { return m_selectedNode; }
    const QSet<NodeIndex>& expandedSmallGroups() const { return m_expandedSmallGroups; }
    QString language() const { return m_language; }
    bool canNavigateBack() const;
    // File and folder names drawn on the chart blocks.
    bool chartLabels() const { return m_chartLabels; }
    // TEMPORARY: scans never finish; the scan screen and music play on until
    // Cancel, to watch the rays.
    bool endlessScan() const { return m_endlessScan; }
    // Music during scans, with the scan rays following it; off by default,
    // when the rays sparkle at random.
    bool scanMusic() const { return m_scanMusic; }
    qint64 scanDurationMs() const { return m_scanDurationMs; }
    qint64 scanStartTime() const { return m_scanStartTime; }

    // Display name of the scan target: "Local Disk (C:)" or a folder name.
    QString targetLabel() const { return m_targetLabel; }
    SizeMode sizeMode() const { return m_sizeMode; }
    // Counted once when a scan completes.
    qint64 fileCount() const { return m_fileCount; }
    int skippedFolders() const { return m_skippedFolders; }

public slots:
    void startScan(const QString& path);
    void startScan(const QStringList& paths);
    void cancelScan();
    // Leave the results and go back to the drive list.
    void resetToIdle();
    void setSizeMode(SizeMode mode);
    void setChartType(ChartType type);
    void setLanguage(const QString& lang);
    void setChartLabels(bool on);
    void setEndlessScan(bool on);
    void setScanMusic(bool on);
    void selectNode(NodeIndex idx);
    void navigateInto(NodeIndex idx);
    void navigateToRoot();
    // One level up; remembered for Back like any other move.
    void navigateUp();
    // Return to the chart root shown before the last move (a chart click,
    // a breadcrumb, Home); one level up when there is no history.
    void navigateBack();
    void toggleSmallGroup(NodeIndex parentIdx);
    void deleteNodeFromTree(NodeIndex idx);
    // To the Recycle Bin / Trash without asking; the system asks when it
    // cannot recycle the item.
    void moveToTrash(NodeIndex idx, quintptr ownerWindow);
    // For good; the caller has asked the user.
    void deletePermanently(NodeIndex idx, quintptr ownerWindow);
    void openInExplorer(NodeIndex idx);
    void copyPath(NodeIndex idx);

signals:
    void stateChanged();
    void scanStateChanged();
    void languageChanged();
    void deleteError(const QString& message);

private slots:
    void onProgressUpdated(ScanProgress progress);
    void onScanCompleted(ScanTree* tree);
    void onScanError(const QString& message);

private:
    void cancelCurrentScan();
    void removePath(NodeIndex idx, quintptr ownerWindow, bool permanently);
    // Show `idx` as the chart root, remembering the current one for Back.
    void setChartRoot(NodeIndex idx);

    ScanState m_scanState = ScanState::Idle;
    QString m_scanError;
    QString m_jobId;
    QStringList m_targetPaths;
    QString m_targetLabel;
    SizeMode m_sizeMode = SizeMode::OnDisk;
    qint64 m_fileCount = 0;
    int m_skippedFolders = 0;
    ScanProgress m_progress;
    qint64 m_scanStartTime = 0;
    qint64 m_scanDurationMs = 0;

    ScanTree* m_tree = nullptr;

    ChartType m_chartType = ChartType::Sunburst;
    NodeIndex m_chartRoot = NoNode;
    // Earlier chart roots, most recent last.
    QVector<NodeIndex> m_history;
    NodeIndex m_selectedNode = NoNode;
    QSet<NodeIndex> m_expandedSmallGroups;
    QString m_language = "en";
    bool m_chartLabels = false;
    bool m_endlessScan = false;
    bool m_scanMusic = false;

    ScanEngine* m_scanEngine = nullptr;
};
