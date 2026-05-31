#pragma once

#include <QObject>
#include <QSet>
#include <QString>
#include <QElapsedTimer>
#include "models/app_types.h"
#include "models/scan_node.h"
#include "models/scan_progress.h"
#include "scanner/tree_utils.h"

class ScanEngine;

class AppState : public QObject {
    Q_OBJECT

public:
    explicit AppState(QObject* parent = nullptr);
    ~AppState() override;

    // State accessors
    ScanState scanState() const { return m_scanState; }
    QString scanError() const { return m_scanError; }
    QString targetPath() const { return m_targetPath; }
    ScanProgress progress() const { return m_progress; }
    ScanNode* tree() const { return m_tree; }
    const TreeIndexes& indexes() const { return m_indexes; }

    AppThemeMode themeMode() const { return m_themeMode; }
    bool detailsOpen() const { return m_detailsOpen; }
    bool settingsOpen() const { return m_settingsOpen; }
    ChartType chartType() const { return m_chartType; }
    ColorMode colorMode() const { return m_colorMode; }
    QString chartRootPath() const { return m_chartRootPath; }
    QString selectedPath() const { return m_selectedPath; }
    const QSet<QString>& expandedSmallGroups() const { return m_expandedSmallGroups; }
    QString language() const { return m_language; }
    bool devMode() const { return m_devMode; }
    qint64 scanDurationMs() const { return m_scanDurationMs; }
    qint64 scanStartTime() const { return m_scanStartTime; }

    bool hasSavedScanData() const;
    QString scanDataPath() const;

public slots:
    void startScan(const QString& path);
    void cancelScan();
    void toggleTheme();
    void toggleDetails();
    void toggleSettings();
    void toggleDevMode();
    void setColorMode(ColorMode mode);
    void setChartType(ChartType type);
    void setLanguage(const QString& lang);
    void selectNode(const QString& path);
    void navigateInto(const QString& path);
    void navigateUp();
    void navigateToRoot();
    void toggleSmallGroup(const QString& parentPath);
    void deleteNodeFromTree(const QString& path);
    void deletePath(const QString& path);
    void openInExplorer(const QString& path);
    void copyPath(const QString& path);
    void saveScanData();
    void loadScanData();

signals:
    void stateChanged();
    void scanStateChanged();
    void themeChanged();
    void languageChanged();
    void deleteError(const QString& message);

private slots:
    void onProgressUpdated(ScanProgress progress);
    void onScanCompleted(ScanNode* root);
    void onScanError(const QString& message);

private:
    void cancelCurrentScan();

    ScanState m_scanState = ScanState::Idle;
    QString m_scanError;
    QString m_jobId;
    QString m_targetPath;
    ScanProgress m_progress;
    qint64 m_scanStartTime = 0;
    qint64 m_scanDurationMs = 0;

    ScanNode* m_tree = nullptr;
    TreeIndexes m_indexes;

    AppThemeMode m_themeMode = AppThemeMode::Dark;
    bool m_detailsOpen = false;
    bool m_settingsOpen = false;
    ChartType m_chartType = ChartType::Sunburst;
    ColorMode m_colorMode = ColorMode::Category;
    QString m_chartRootPath;
    QString m_selectedPath;
    QSet<QString> m_expandedSmallGroups;
    QString m_language = "en";
    bool m_devMode = false;

    ScanEngine* m_scanEngine = nullptr;
};
