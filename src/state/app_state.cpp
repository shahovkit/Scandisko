#include "app_state.h"
#include "scanner/scan_engine.h"
#include "i18n/strings.h"
#include <QApplication>
#include <QClipboard>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QCoreApplication>
#include <QFileInfo>
#include <QDesktopServices>
#include <QUrl>

AppState::AppState(QObject* parent)
    : QObject(parent)
{
    qRegisterMetaType<ScanProgress>("ScanProgress");
}

AppState::~AppState() {
    cancelCurrentScan();
    delete m_tree;
}

QString AppState::scanDataPath() const {
    return QCoreApplication::applicationDirPath() + "/scan_data.json";
}

bool AppState::hasSavedScanData() const {
    return QFile::exists(scanDataPath());
}

void AppState::cancelCurrentScan() {
    if (m_scanEngine) {
        m_scanEngine->cancel();
        m_scanEngine->wait();
        m_scanEngine->deleteLater();
        m_scanEngine = nullptr;
    }
}

void AppState::startScan(const QString& path) {
    cancelCurrentScan();

    delete m_tree;
    m_tree = nullptr;
    m_indexes = TreeIndexes();
    m_chartRootPath.clear();
    m_selectedPath.clear();
    m_scanError.clear();
    m_progress = ScanProgress();
    m_expandedSmallGroups.clear();

    m_targetPath = path;
    m_jobId = QString::number(QDateTime::currentMSecsSinceEpoch());
    m_scanStartTime = QDateTime::currentMSecsSinceEpoch();
    m_scanDurationMs = 0;
    m_scanState = ScanState::Scanning;

    m_scanEngine = new ScanEngine(path, m_jobId);
    connect(m_scanEngine, &ScanEngine::progressUpdated, this, &AppState::onProgressUpdated);
    connect(m_scanEngine, &ScanEngine::scanCompleted, this, &AppState::onScanCompleted);
    connect(m_scanEngine, &ScanEngine::scanError, this, &AppState::onScanError);
    connect(m_scanEngine, &QThread::finished, m_scanEngine, &QObject::deleteLater);
    m_scanEngine->start();

    emit scanStateChanged();
    emit stateChanged();
}

void AppState::cancelScan() {
    cancelCurrentScan();
    m_scanState = ScanState::Idle;
    m_progress = ScanProgress();
    emit scanStateChanged();
    emit stateChanged();
}

void AppState::onProgressUpdated(ScanProgress progress) {
    m_progress = progress;
    emit stateChanged();
}

void AppState::onScanCompleted(ScanNode* root) {
    m_scanDurationMs = QDateTime::currentMSecsSinceEpoch() - m_scanStartTime;
    m_scanState = ScanState::Building;
    m_progress = ScanProgress();
    emit stateChanged();

    m_tree = root;
    m_indexes = buildIndexes(root);
    m_chartRootPath = root->path;
    m_scanState = ScanState::Completed;

    m_scanEngine = nullptr; // will be deleted via deleteLater

    if (m_devMode) saveScanData();

    emit scanStateChanged();
    emit stateChanged();
}

void AppState::onScanError(const QString& message) {
    m_scanState = ScanState::Error;
    m_scanError = message;
    m_scanEngine = nullptr;
    emit scanStateChanged();
    emit stateChanged();
}

void AppState::toggleTheme() {
    m_themeMode = (m_themeMode == AppThemeMode::Dark) ? AppThemeMode::Light : AppThemeMode::Dark;
    emit themeChanged();
    emit stateChanged();
}

void AppState::toggleDetails() {
    m_detailsOpen = !m_detailsOpen;
    emit stateChanged();
}

void AppState::toggleSettings() {
    m_settingsOpen = !m_settingsOpen;
    emit stateChanged();
}

void AppState::toggleDevMode() {
    m_devMode = !m_devMode;
    emit stateChanged();
}

void AppState::setColorMode(ColorMode mode) {
    m_colorMode = mode;
    emit stateChanged();
}

void AppState::setChartType(ChartType type) {
    m_chartType = type;
    emit stateChanged();
}

void AppState::setLanguage(const QString& lang) {
    m_language = lang;
    Strings::instance().setLanguage(lang);
    emit languageChanged();
    emit stateChanged();
}

void AppState::selectNode(const QString& path) {
    m_selectedPath = path;
    emit stateChanged();
}

void AppState::navigateInto(const QString& path) {
    auto* node = findNode(m_indexes, path);
    if (node && node->kind == ScanNodeKind::Directory) {
        m_chartRootPath = path;
        m_expandedSmallGroups.clear();
        emit stateChanged();
    }
}

void AppState::navigateUp() {
    if (m_chartRootPath.isEmpty() || !m_tree) return;
    QString parentPath = m_indexes.parentByPath.value(m_chartRootPath);
    if (!parentPath.isEmpty()) {
        m_chartRootPath = parentPath;
        emit stateChanged();
    }
}

void AppState::navigateToRoot() {
    if (m_tree) {
        m_chartRootPath = m_tree->path;
        emit stateChanged();
    }
}

void AppState::toggleSmallGroup(const QString& parentPath) {
    if (m_expandedSmallGroups.contains(parentPath))
        m_expandedSmallGroups.remove(parentPath);
    else
        m_expandedSmallGroups.insert(parentPath);
    emit stateChanged();
}

void AppState::deleteNodeFromTree(const QString& path) {
    if (!m_tree) return;

    QString parentPath = m_indexes.parentByPath.value(path);
    auto result = removeNode(m_tree, path, m_indexes);

    if (m_selectedPath == path)
        m_selectedPath = parentPath;

    if (m_chartRootPath == path)
        m_chartRootPath = parentPath.isEmpty() ? m_tree->path : parentPath;

    m_indexes = buildIndexes(result.updatedRoot);

    emit stateChanged();
}

void AppState::deletePath(const QString& path) {
    QFileInfo info(path);
    bool ok = false;
    if (info.isDir()) {
        ok = QDir(path).removeRecursively();
    } else {
        ok = QFile::remove(path);
    }
    if (ok) {
        deleteNodeFromTree(path);
    } else {
        emit deleteError(Strings::instance().t("errors.delete_in_use"));
    }
}

void AppState::openInExplorer(const QString& path) {
#if defined(Q_OS_WIN)
    QProcess::startDetached("explorer", {"/select,", QDir::toNativeSeparators(path)});
#elif defined(Q_OS_MACOS)
    // -R reveals and selects the item in Finder (parent dir opens with it highlighted).
    QProcess::startDetached("open", {"-R", path});
#else
    // No portable "select the file" on Linux; open the containing folder.
    QFileInfo info(path);
    QString dir = info.isDir() ? info.absoluteFilePath() : info.absolutePath();
    QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
#endif
}

void AppState::copyPath(const QString& path) {
    QApplication::clipboard()->setText(path);
}

void AppState::saveScanData() {
    if (!m_tree) return;
    QFile file(scanDataPath());
    if (file.open(QIODevice::WriteOnly)) {
        QJsonDocument doc(m_tree->toJson());
        file.write(doc.toJson(QJsonDocument::Compact));
    }
}

void AppState::loadScanData() {
    QFile file(scanDataPath());
    if (!file.exists() || !file.open(QIODevice::ReadOnly)) return;

    m_scanState = ScanState::Building;
    emit stateChanged();

    QByteArray data = file.readAll();
    QJsonDocument doc = QJsonDocument::fromJson(data);
    if (doc.isNull()) {
        m_scanState = ScanState::Idle;
        emit stateChanged();
        return;
    }

    delete m_tree;
    m_tree = ScanNode::fromJson(doc.object());
    m_indexes = buildIndexes(m_tree);
    m_chartRootPath = m_tree->path;
    m_targetPath = m_tree->path;
    m_scanState = ScanState::Completed;
    emit scanStateChanged();
    emit stateChanged();
}
