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
    ScanNode* node;
    ScanNode* parentNode;  // for Aggregate (nullptr for root)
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
    auto* root = new ScanNode(rootName, resolved, ScanNodeKind::Directory, 0, true);

    QStringList inaccessibleDirs;

    QStack<StackFrame> stack;
    stack.push({StackFrame::Aggregate, {}, root, nullptr});
    stack.push({StackFrame::Expand, resolved, root, nullptr});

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
            if (m_cancelled.loadAcquire()) { delete root; return; }

            StackFrame frame = stack.pop();

            if (frame.type == StackFrame::Aggregate) {
                qint64 dirSize = 0;
                for (auto* child : frame.node->children)
                    dirSize += child->size;
                frame.node->size = dirSize;
                if (frame.parentNode)
                    frame.parentNode->size += dirSize;
                continue;
            }

            // Expand — enumerate this directory via the platform backend.
            currentPath = frame.dirPath;
            ScanDirListing listing = backend.listDirectory(frame.dirPath);

            if (!listing.accessible) {
                frame.node->accessible = false;
                inaccessibleDirs.append(frame.dirPath);
                emitProgressFn(ScanPhase::Scanning);
                continue;
            }

            for (const auto& e : listing.entries) {
                if (m_cancelled.loadAcquire()) { delete root; return; }

                itemsProcessed++;

                if (e.isDir) {
                    auto* dirNode = new ScanNode(e.name, e.fullPath, ScanNodeKind::Directory, 0, true);
                    frame.node->children.append(dirNode);
                    stack.push({StackFrame::Aggregate, {}, dirNode, frame.node});
                    stack.push({StackFrame::Expand, e.fullPath, dirNode, nullptr});
                } else {
                    auto* fileNode = new ScanNode(e.name, e.fullPath, ScanNodeKind::File, e.size, true);
                    frame.node->children.append(fileNode);
                    bytesAccounted += e.size;
                    insertTopFile(topFiles, {e.fullPath, e.name, e.size});
                }

                emitProgressFn(ScanPhase::Scanning);
            }
        }

        // Drive root: add free-space and inaccessible nodes
        if (driveRoot && space.valid) {
            qint64 scannedSize = root->size;
            qint64 occupied = space.total - space.free;
            QChar sep = QDir::separator();

            auto* freeNode = new ScanNode("Free", resolved + sep + "Free",
                                          ScanNodeKind::FreeSpace, space.free, true);
            root->children.prepend(freeNode);

            qint64 inaccessibleSize = std::max(occupied - scannedSize, qint64(0));
            inaccessibleSize = std::min(inaccessibleSize, occupied);
            auto* inaccNode = new ScanNode("[Inaccessible]", resolved + sep + "[Inaccessible]",
                                           ScanNodeKind::Inaccessible, inaccessibleSize, false);
            inaccNode->inaccessibleDirs = inaccessibleDirs;
            root->children.insert(1, inaccNode);

            root->size = space.total;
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

        emit scanCompleted(root);
    } catch (const std::exception& e) {
        delete root;
        emit scanError(QString::fromStdString(e.what()));
    } catch (...) {
        delete root;
        emit scanError("Unknown error during scan");
    }
}
