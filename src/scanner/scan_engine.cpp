#include "scan_engine.h"
#include "scan_backend.h"
#include <QDir>
#include <QFileInfo>
#include <QElapsedTimer>
#include <QStack>
#include <algorithm>

static const int TopFilesCount = 20;
static const int ProgressIntervalMs = 200;

ScanEngine::ScanEngine(const QString& targetPath, const QString& jobId, QObject* parent)
    : QThread(parent), m_targetPath(targetPath), m_jobId(jobId)
{
}

ScanEngine::~ScanEngine() {
    cancel();
    wait();
}

void ScanEngine::cancel() {
    m_cancelled.storeRelease(1);
}

void ScanEngine::insertTopFile(QVector<TopFileEntry>& topFiles, const TopFileEntry& entry) const {
    if (topFiles.size() < TopFilesCount || entry.size > topFiles.last().size) {
        topFiles.append(entry);
        std::sort(topFiles.begin(), topFiles.end(),
                  [](const TopFileEntry& a, const TopFileEntry& b) { return a.size > b.size; });
        if (topFiles.size() > TopFilesCount)
            topFiles.removeLast();
    }
}

struct StackFrame {
    enum Type { Expand, Aggregate };
    Type type;
    QString dirPath;       // for Expand
    NodeIndex nodeIdx;
    NodeIndex parentIdx;   // for Aggregate (NoNode for root)
};

void ScanEngine::run() {
    ScanBackend backend;

    QString resolved = backend.normalizeRoot(m_targetPath);
    backend.setRoot(resolved);

    int itemsProcessed = 0;
    qint64 bytesAccounted = 0;
    QString currentPath = resolved;
    QVector<TopFileEntry> topFiles;

    bool driveRoot = backend.isDriveRoot(resolved);
    ScanDiskSpace space;
    if (driveRoot)
        space = backend.queryDiskSpace(resolved);
    qint64 estimatedTotalBytes = (driveRoot && space.valid)
                                     ? (space.total - space.free) : -1;

    QString rootName = QFileInfo(resolved).fileName();
    if (rootName.isEmpty()) rootName = resolved;

    auto* tree = new ScanTree();
    NodeIndex rootIdx = tree->addNode(NoNode, rootName, ScanNodeKind::Directory, 0, true);

    QStringList inaccessibleDirs;

    QStack<StackFrame> stack;
    stack.push({StackFrame::Aggregate, {}, rootIdx, NoNode});
    stack.push({StackFrame::Expand, resolved, rootIdx, NoNode});

    QElapsedTimer progressTimer;
    progressTimer.start();

    auto emitProgressFn = [&](ScanPhase phase) {
        if (progressTimer.elapsed() < ProgressIntervalMs) return;
        progressTimer.restart();

        ScanProgress p;
        p.jobId = m_jobId;
        p.phase = phase;
        p.itemsProcessed = itemsProcessed;
        p.bytesAccounted = bytesAccounted;
        p.estimatedTotalBytes = estimatedTotalBytes;
        p.currentPath = currentPath;
        p.topFiles = topFiles;
        if (estimatedTotalBytes > 0)
            p.percent = std::min(static_cast<double>(bytesAccounted) / estimatedTotalBytes, 1.0);
        emit progressUpdated(p);
    };

    try {
        while (!stack.isEmpty()) {
            if (m_cancelled.loadAcquire()) { delete tree; return; }

            StackFrame frame = stack.pop();

            if (frame.type == StackFrame::Aggregate) {
                // Sum children sizes
                qint64 dirSize = 0;
                NodeIndex child = tree->firstChild(frame.nodeIdx);
                while (child != NoNode) {
                    dirSize += tree->size(child);
                    child = tree->nextSibling(child);
                }
                tree->node(frame.nodeIdx).size = dirSize;
                if (frame.parentIdx != NoNode)
                    tree->node(frame.parentIdx).size += dirSize;
                continue;
            }

            // Expand — enumerate this directory via the platform backend.
            currentPath = frame.dirPath;
            ScanDirListing listing = backend.listDirectory(frame.dirPath);

            if (!listing.accessible) {
                tree->node(frame.nodeIdx).setAccessible(false);
                inaccessibleDirs.append(frame.dirPath);
                emitProgressFn(ScanPhase::Scanning);
                continue;
            }

            for (const auto& e : listing.entries) {
                if (m_cancelled.loadAcquire()) { delete tree; return; }

                itemsProcessed++;

                if (e.isDir) {
                    NodeIndex dirIdx = tree->addNode(frame.nodeIdx, e.name,
                                                     ScanNodeKind::Directory, 0, true);
                    stack.push({StackFrame::Aggregate, {}, dirIdx, frame.nodeIdx});
                    stack.push({StackFrame::Expand, e.fullPath, dirIdx, NoNode});
                } else {
                    tree->addNode(frame.nodeIdx, e.name, ScanNodeKind::File, e.size, true);
                    bytesAccounted += e.size;
                    insertTopFile(topFiles, {e.fullPath, e.name, e.size});
                }

                emitProgressFn(ScanPhase::Scanning);
            }
        }

        // Drive root: add free-space and inaccessible nodes
        if (driveRoot && space.valid) {
            qint64 scannedSize = tree->size(rootIdx);
            qint64 occupied = space.total - space.free;

            NodeIndex freeIdx = tree->prependChild(rootIdx, QStringLiteral("Free"),
                                                   ScanNodeKind::FreeSpace, space.free, true);

            qint64 inaccessibleSize = std::max(occupied - scannedSize, qint64(0));
            inaccessibleSize = std::min(inaccessibleSize, occupied);
            NodeIndex inaccIdx = tree->insertAfter(rootIdx, freeIdx,
                                                   QStringLiteral("[Inaccessible]"),
                                                   ScanNodeKind::Inaccessible, inaccessibleSize, false);
            tree->setInaccessibleDirs(inaccIdx, inaccessibleDirs);

            tree->node(rootIdx).size = space.total;
        }

        // Final progress
        {
            ScanProgress p;
            p.jobId = m_jobId;
            p.phase = ScanPhase::Finalizing;
            p.itemsProcessed = itemsProcessed;
            p.bytesAccounted = bytesAccounted;
            p.estimatedTotalBytes = estimatedTotalBytes;
            p.currentPath = resolved;
            p.topFiles = topFiles;
            p.percent = (estimatedTotalBytes > 0) ? 1.0 : -1.0;
            emit progressUpdated(p);
        }

        emit scanCompleted(tree);
    } catch (const std::exception& e) {
        delete tree;
        emit scanError(QString::fromStdString(e.what()));
    } catch (...) {
        delete tree;
        emit scanError("Unknown error during scan");
    }
}
