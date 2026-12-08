#include "app_state.h"
#include "scanner/scan_engine.h"
#include "i18n/strings.h"
#include "platform/system_info.h"
#include "platform/file_ops.h"
#include <QApplication>
#include <QClipboard>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QProcess>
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

void AppState::cancelCurrentScan() {
    if (m_scanEngine) {
        m_scanEngine->cancel();
        m_scanEngine->wait();
        m_scanEngine->deleteLater();
        m_scanEngine = nullptr;
    }
}

void AppState::startScan(const QString& path) {
    startScan(QStringList{path});
}

void AppState::startScan(const QStringList& paths) {
    if (paths.isEmpty()) return;
    cancelCurrentScan();

    delete m_tree;
    m_tree = nullptr;
    m_chartRoot = NoNode;
    m_history.clear();
    m_selectedNode = NoNode;
    m_scanError.clear();
    m_progress = ScanProgress();
    m_expandedSmallGroups.clear();

    m_targetPaths = paths;
    m_targetLabel = paths.size() == 1
        ? SystemInfo::displayNameForPath(paths.first())
        : Strings::instance().t("drives.count", {{"count", QString::number(paths.size())}});
    m_fileCount = 0;
    m_skippedFolders = 0;
    m_jobId = QString::number(QDateTime::currentMSecsSinceEpoch());
    m_scanStartTime = QDateTime::currentMSecsSinceEpoch();
    m_scanDurationMs = 0;
    m_scanState = ScanState::Scanning;

    m_scanEngine = new ScanEngine(paths, m_jobId);
#ifdef SCANDISKO_DEV_TOOLS
    m_scanEngine->setEndless(m_endlessScan);
#endif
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

void AppState::resetToIdle() {
    cancelCurrentScan();
    delete m_tree;
    m_tree = nullptr;
    m_chartRoot = NoNode;
    m_history.clear();
    m_selectedNode = NoNode;
    m_expandedSmallGroups.clear();
    m_scanError.clear();
    m_progress = ScanProgress();
    m_scanState = ScanState::Idle;
    emit scanStateChanged();
    emit stateChanged();
}

void AppState::setSizeMode(SizeMode mode) {
    if (m_sizeMode == mode) return;
    m_sizeMode = mode;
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
    m_history.clear();

    m_fileCount = 0;
    m_skippedFolders = 0;
    for (NodeIndex i = 0; i < tree->nodeCount(); ++i) {
        const ScanNodeKind k = tree->kind(i);
        if (k == ScanNodeKind::File)
            ++m_fileCount;
        else if (k == ScanNodeKind::Directory && !tree->accessible(i))
            ++m_skippedFolders;
    }
    m_scanState = ScanState::Completed;

    m_scanEngine = nullptr; // will be deleted via deleteLater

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

void AppState::setChartLabels(bool on) {
    if (m_chartLabels == on) return;
    m_chartLabels = on;
    emit stateChanged();
}

void AppState::setScanMusic(bool on) {
    if (m_scanMusic == on) return;
    m_scanMusic = on;
    emit stateChanged();
}

#ifdef SCANDISKO_DEV_TOOLS
void AppState::setEndlessScan(bool on) {
    if (m_endlessScan == on) return;
    m_endlessScan = on;
    emit stateChanged();
}
#endif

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

void AppState::setChartRoot(NodeIndex idx) {
    if (idx == m_chartRoot) return;
    if (m_chartRoot != NoNode)
        m_history.append(m_chartRoot);
    m_chartRoot = idx;
    m_expandedSmallGroups.clear();
    emit stateChanged();
}

void AppState::navigateInto(NodeIndex idx) {
    if (!m_tree || idx == NoNode) return;
    if (m_tree->kind(idx) == ScanNodeKind::Directory)
        setChartRoot(idx);
}

void AppState::navigateUp() {
    if (!m_tree || m_chartRoot == NoNode) return;
    const NodeIndex parentIdx = m_tree->parent(m_chartRoot);
    if (parentIdx != NoNode)
        setChartRoot(parentIdx);
}

void AppState::navigateToRoot() {
    if (m_tree)
        setChartRoot(m_tree->root());
}

bool AppState::canNavigateBack() const {
    return m_tree && (!m_history.isEmpty()
                      || (m_chartRoot != NoNode && m_tree->parent(m_chartRoot) != NoNode));
}

void AppState::navigateBack() {
    if (!m_tree || m_chartRoot == NoNode) return;
    NodeIndex target = NoNode;
    if (!m_history.isEmpty())
        target = m_history.takeLast();
    else
        target = m_tree->parent(m_chartRoot);
    if (target == NoNode || target == m_chartRoot) return;
    m_chartRoot = target;
    m_expandedSmallGroups.clear();
    emit stateChanged();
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

    // Forget history entries inside the removed subtree.
    auto inRemoved = [this, idx](NodeIndex n) {
        for (; n != NoNode; n = m_tree->parent(n))
            if (n == idx) return true;
        return false;
    };
    m_history.removeIf(inRemoved);
    // Drop repeats the removal left next to each other.
    for (qsizetype i = m_history.size() - 1; i > 0; --i)
        if (m_history[i] == m_history[i - 1]) m_history.removeAt(i);

    const bool rootRemoved = inRemoved(m_chartRoot);
    const bool selectionRemoved = m_selectedNode != NoNode && inRemoved(m_selectedNode);
    m_tree->removeSubtree(idx);

    // A selection inside the removed subtree moves to what is left above it.
    if (selectionRemoved)
        m_selectedNode = parentIdx;

    if (rootRemoved) {
        m_chartRoot = (parentIdx != NoNode) ? parentIdx : m_tree->root();
        if (!m_history.isEmpty() && m_history.last() == m_chartRoot)
            m_history.removeLast();
    }

    emit stateChanged();
}

void AppState::moveToTrash(NodeIndex idx, quintptr ownerWindow) {
    removePath(idx, ownerWindow, false);
}

void AppState::deletePermanently(NodeIndex idx, quintptr ownerWindow) {
    removePath(idx, ownerWindow, true);
}

void AppState::removePath(NodeIndex idx, quintptr ownerWindow, bool permanently) {
    if (!m_tree || idx == NoNode || idx >= m_tree->nodeCount()) return;

    // Never a whole drive or the scanned folder itself.
    if (m_tree->isScanRoot(idx)) return;

    const QString nodePath = m_tree->path(idx);
    const FileOps::Result result = permanently ? FileOps::deletePermanently(nodePath, ownerWindow)
                                               : FileOps::moveToTrash(nodePath, ownerWindow);
    switch (result) {
    case FileOps::Result::Done:
        deleteNodeFromTree(idx);
        break;
    case FileOps::Result::Cancelled:
        break;   // the user said no in a system dialog
    case FileOps::Result::Failed:
        emit deleteError(Strings::instance().t("errors.delete_in_use"));
        break;
    }
}

void AppState::openInExplorer(NodeIndex idx) {
    if (!m_tree || idx == NoNode) return;
    QString path = m_tree->path(idx);
#if defined(Q_OS_WIN)
    QProcess::startDetached(QStringLiteral("explorer"),
                            {QStringLiteral("/select,"), QDir::toNativeSeparators(path)});
#elif defined(Q_OS_MACOS)
    QProcess::startDetached(QStringLiteral("open"), {QStringLiteral("-R"), path});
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
