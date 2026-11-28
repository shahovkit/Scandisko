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
    m_chartRoot = NoNode;
    m_selectedNode = NoNode;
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

void AppState::onScanCompleted(ScanTree* tree) {
    m_scanDurationMs = QDateTime::currentMSecsSinceEpoch() - m_scanStartTime;
    m_scanState = ScanState::Building;
    m_progress = ScanProgress();
    emit stateChanged();

    m_tree = tree;
    m_chartRoot = tree->root();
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

void AppState::selectNode(NodeIndex idx) {
    m_selectedNode = idx;
    emit stateChanged();
}

void AppState::navigateInto(NodeIndex idx) {
    if (!m_tree || idx == NoNode) return;
    if (m_tree->kind(idx) == ScanNodeKind::Directory) {
        m_chartRoot = idx;
        m_expandedSmallGroups.clear();
        emit stateChanged();
    }
}

void AppState::navigateUp() {
    if (!m_tree || m_chartRoot == NoNode) return;
    NodeIndex parentIdx = m_tree->parent(m_chartRoot);
    if (parentIdx != NoNode) {
        m_chartRoot = parentIdx;
        emit stateChanged();
    }
}

void AppState::navigateToRoot() {
    if (m_tree) {
        m_chartRoot = m_tree->root();
        emit stateChanged();
    }
}

void AppState::toggleSmallGroup(NodeIndex parentIdx) {
    if (m_expandedSmallGroups.contains(parentIdx))
        m_expandedSmallGroups.remove(parentIdx);
    else
        m_expandedSmallGroups.insert(parentIdx);
    emit stateChanged();
}

void AppState::deleteNodeFromTree(NodeIndex idx) {
    if (!m_tree || idx == NoNode) return;

    NodeIndex parentIdx = m_tree->parent(idx);
    m_tree->removeSubtree(idx);

    if (m_selectedNode == idx)
        m_selectedNode = parentIdx;

    if (m_chartRoot == idx)
        m_chartRoot = (parentIdx != NoNode) ? parentIdx : m_tree->root();

    emit stateChanged();
}

void AppState::deletePath(NodeIndex idx) {
    if (!m_tree || idx == NoNode) return;

    QString nodePath = m_tree->path(idx);
    QFileInfo info(nodePath);
    bool ok = false;
    if (info.isDir()) {
        ok = QDir(nodePath).removeRecursively();
    } else {
        ok = QFile::remove(nodePath);
    }
    if (ok) {
        deleteNodeFromTree(idx);
    } else {
        emit deleteError(Strings::instance().t("errors.delete_in_use"));
    }
}

void AppState::openInExplorer(NodeIndex idx) {
    if (!m_tree || idx == NoNode) return;
    QString path = m_tree->path(idx);
#if defined(Q_OS_WIN)
    QProcess::startDetached("explorer", {"/select,", QDir::toNativeSeparators(path)});
#elif defined(Q_OS_MACOS)
    QProcess::startDetached("open", {"-R", path});
#else
    QFileInfo info(path);
    QString dir = info.isDir() ? info.absoluteFilePath() : info.absolutePath();
    QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
#endif
}

void AppState::copyPath(NodeIndex idx) {
    if (!m_tree || idx == NoNode) return;
    QApplication::clipboard()->setText(m_tree->path(idx));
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
    m_tree = ScanTree::fromJson(doc.object());
    m_chartRoot = m_tree->root();
    m_targetPath = m_tree->path(m_tree->root());
    m_scanState = ScanState::Completed;
    emit scanStateChanged();
    emit stateChanged();
}
