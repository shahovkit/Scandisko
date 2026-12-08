#include "core/app_types.h"
#include "core/scan_tree.h"
#include "scanner/scan_backend.h"
#include "scanner/scan_engine.h"
#include "test_util.h"
#include <QtTest>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <system_error>
#include <utility>

using namespace Qt::StringLiterals;

using TestUtil::child;
using TestUtil::childNames;

class TestScanner : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void scanFolder();
    void folderSizesRollUp();
    void folderScanPathsAreAbsolute();
    void scanSeveralFolders();
    void missingFolderIsInaccessible();
    void hardLinksCountOnce();
    void largeFolder();
    void diskSpace();
    void nothingToScan();
    void cancel();

private:
    // Runs a scan to the end on this thread's behalf; null on error.
    std::unique_ptr<ScanTree> scan(const QStringList& paths, QString* error = nullptr);

    QTemporaryDir m_dir;
    QTemporaryDir m_dir2;
};

void TestScanner::initTestCase() {
    QVERIFY(m_dir.isValid());
    QVERIFY(m_dir2.isValid());
    TestUtil::makeSampleTree(QDir(m_dir.path()));
    TestUtil::writeFile(QDir(m_dir2.path()), QStringLiteral("only.txt"), 123);
}

std::unique_ptr<ScanTree> TestScanner::scan(const QStringList& paths, QString* error) {
    std::unique_ptr<ScanTree> tree;
    QString err;
    ScanEngine engine(paths, QStringLiteral("job"));
    connect(
        &engine, &ScanEngine::scanCompleted, this, [&tree](ScanTree* t) { tree.reset(t); },
        Qt::DirectConnection);
    connect(
        &engine, &ScanEngine::scanError, this, [&err](const QString& m) { err = m; }, Qt::DirectConnection);
    engine.start();
    if (!engine.wait(30000)) qWarning("scan did not finish");
    if (error) *error = std::move(err);
    return tree;
}

void TestScanner::scanFolder() {
    const auto tree = scan({m_dir.path()});
    QVERIFY(tree);
    const ScanTree& t = *tree;
    const NodeIndex root = t.root();

    // A folder is no drive root: no free-space or inaccessible entries.
    QCOMPARE(t.nodeCount(), 8u);
    QVERIFY(!t.hasVirtualRoot());
    QCOMPARE(t.name(root), QFileInfo(m_dir.path()).fileName());
    QCOMPARE(t.kind(root), ScanNodeKind::Directory);

    QStringList top = childNames(t, root);
    top.sort();
    QCOMPARE(top, (QStringList{u"a.bin"_s, u"docs"_s, u"empty"_s}));

    const NodeIndex a = child(t, root, QStringLiteral("a.bin"));
    const NodeIndex docs = child(t, root, QStringLiteral("docs"));
    const NodeIndex empty = child(t, root, QStringLiteral("empty"));
    QVERIFY(a != NoNode && docs != NoNode && empty != NoNode);
    QCOMPARE(t.kind(a), ScanNodeKind::File);
    QCOMPARE(t.kind(docs), ScanNodeKind::Directory);
    QCOMPARE(t.kind(empty), ScanNodeKind::Directory);
    QCOMPARE(t.childCount(empty), 0u);
    QVERIFY(t.accessible(docs));

    QStringList inDocs = childNames(t, docs);
    inDocs.sort();
    QCOMPARE(inDocs, (QStringList{u"big.dat"_s, u"deep"_s, u"readme.txt"_s}));
    const NodeIndex deep = child(t, docs, QStringLiteral("deep"));
    QCOMPARE(childNames(t, deep), QStringList{u"inner.txt"_s});

    // Logical sizes are the bytes written.
    QCOMPARE(t.logicalSize(a), 1000);
    QCOMPARE(t.logicalSize(child(t, docs, QStringLiteral("readme.txt"))), 300);
    QCOMPARE(t.logicalSize(child(t, docs, QStringLiteral("big.dat"))), 5000);
    QCOMPARE(t.logicalSize(child(t, deep, QStringLiteral("inner.txt"))), 50);
    QCOMPARE(t.logicalSize(deep), 50);
    QCOMPARE(t.logicalSize(docs), 5350);
    QCOMPARE(t.logicalSize(empty), 0);
    QCOMPARE(t.logicalSize(root), 6350);
}

void TestScanner::folderSizesRollUp() {
    const auto tree = scan({m_dir.path()});
    QVERIFY(tree);
    const ScanTree& t = *tree;
    // Space on disk depends on the file system (tiny files can live inside
    // the MFT on NTFS and take none), but folders always hold their sum.
    for (NodeIndex n = 0; n < t.nodeCount(); ++n) {
        QVERIFY(t.size(n) >= 0);
        if (t.kind(n) != ScanNodeKind::Directory) continue;
        qint64 sum = 0, logical = 0;
        for (NodeIndex c = t.firstChild(n); c != NoNode; c = t.nextSibling(c)) {
            sum += t.size(c);
            logical += t.logicalSize(c);
        }
        QCOMPARE(t.size(n), sum);
        QCOMPARE(t.logicalSize(n), logical);
    }
    const NodeIndex big = child(t, child(t, t.root(), QStringLiteral("docs")), QStringLiteral("big.dat"));
    QVERIFY(t.size(big) >= 5000);   // too big to be stored inside the MFT
}

void TestScanner::folderScanPathsAreAbsolute() {
    const auto tree = scan({m_dir.path()});
    QVERIFY(tree);
    const ScanTree& t = *tree;
    const NodeIndex docs = child(t, t.root(), QStringLiteral("docs"));
    const NodeIndex deep = child(t, docs, QStringLiteral("deep"));
    const NodeIndex inner = child(t, deep, QStringLiteral("inner.txt"));
    const QDir dir(m_dir.path());
    // The root is named after the folder alone, but paths (Copy path, Show in
    // Explorer, Delete) are full ones that point at the real files.
    QCOMPARE(t.name(t.root()), QFileInfo(m_dir.path()).fileName());
    QCOMPARE(t.path(t.root()), QDir::toNativeSeparators(dir.absolutePath()));
    QCOMPARE(t.path(docs), QDir::toNativeSeparators(dir.filePath(QStringLiteral("docs"))));
    QCOMPARE(t.path(inner), QDir::toNativeSeparators(dir.filePath(QStringLiteral("docs/deep/inner.txt"))));
    QVERIFY(QFileInfo::exists(t.path(inner)));
}

void TestScanner::scanSeveralFolders() {
    const auto tree = scan({m_dir.path(), m_dir2.path()});
    QVERIFY(tree);
    const ScanTree& t = *tree;
    QVERIFY(t.hasVirtualRoot());
    QCOMPARE(t.childCount(t.root()), 2u);

    const NodeIndex first = t.firstChild(t.root());
    const NodeIndex second = t.nextSibling(first);
    QCOMPARE(t.name(first), QFileInfo(m_dir.path()).fileName());
    QCOMPARE(t.name(second), QFileInfo(m_dir2.path()).fileName());
    QVERIFY(t.isScanRoot(first));
    QVERIFY(t.isScanRoot(second));
    QCOMPARE(t.logicalSize(first), 6350);
    QCOMPARE(t.logicalSize(second), 123);
    QCOMPARE(t.logicalSize(t.root()), 6350 + 123);
    QCOMPARE(t.size(t.root()), t.size(first) + t.size(second));
    QCOMPARE(t.nodeCount(), 1u + 8u + 2u);

    const NodeIndex only = child(t, second, QStringLiteral("only.txt"));
    QCOMPARE(t.path(only),
             QDir::toNativeSeparators(QDir(m_dir2.path()).filePath(QStringLiteral("only.txt"))));
    QCOMPARE(t.path(first), QDir::toNativeSeparators(QDir(m_dir.path()).absolutePath()));
}

void TestScanner::missingFolderIsInaccessible() {
    const QString missing = QDir(m_dir.path()).filePath(QStringLiteral("does-not-exist"));
    QString error;
    const auto tree = scan({missing}, &error);
    QVERIFY(tree);
    QVERIFY(error.isEmpty());
    QCOMPARE(tree->nodeCount(), 1u);
    QVERIFY(!tree->accessible(tree->root()));
    QCOMPARE(tree->size(tree->root()), 0);
}

void TestScanner::hardLinksCountOnce() {
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QDir d(dir.path());
    TestUtil::writeFile(d, QStringLiteral("file.bin"), 5000);
    QVERIFY(d.mkpath(QStringLiteral("sub")));
    std::error_code error;
    for (const char* link : {"link1.bin", "sub/link2.bin"}) {
        std::filesystem::create_hard_link(d.filePath(QStringLiteral("file.bin")).toStdWString(),
                                          d.filePath(QString::fromLatin1(link)).toStdWString(), error);
        if (error)
            QSKIP(
                qPrintable(QStringLiteral("no hard links here: ") + QString::fromStdString(error.message())));
    }
    const auto tree = scan({dir.path()});
    QVERIFY(tree);
    // Three names, one file: whichever name is listed first counts it.
    QCOMPARE(tree->logicalSize(tree->root()), 5000);
    QCOMPARE(tree->nodeCount(), 1u + 1u + 1u);   // the root, sub and one file
#else
    QSKIP("this platform's backend counts every hard link");
#endif
}

void TestScanner::largeFolder() {
    // More entries than the backend's prefetch threshold (16,000; macOS reads
    // such folders' inode records ahead on every worker), and more files than
    // the hard-link set's first table holds (Windows).
    constexpr int Files = 16500;
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QDir big(QDir(dir.path()).filePath(QStringLiteral("big")));
    QVERIFY(QDir(dir.path()).mkpath(QStringLiteral("big")));
    for (int i = 0; i < Files; ++i) {
        QFile f(big.filePath(QStringLiteral("f%1").arg(i)));
        QVERIFY(f.open(QIODevice::WriteOnly));
        QCOMPARE(f.write("x", 1), 1);
    }
    const auto tree = scan({dir.path()});
    QVERIFY(tree);
    const NodeIndex bigNode = child(*tree, tree->root(), QStringLiteral("big"));
    QVERIFY(bigNode != NoNode);
    QCOMPARE(tree->childCount(bigNode), static_cast<uint32_t>(Files));
    QCOMPARE(tree->logicalSize(bigNode), Files);
}

void TestScanner::diskSpace() {
    ScanBackend backend;
    const ScanDiskSpace space = backend.queryDiskSpace(m_dir.path());
    QVERIFY(space.valid);
    QVERIFY(space.total > 0);
    QVERIFY(space.free >= 0 && space.free <= space.total);
    QVERIFY(!backend.isDriveRoot(m_dir.path()));
}

void TestScanner::nothingToScan() {
    QString error;
    const auto tree = scan({}, &error);
    QVERIFY(!tree);
    QCOMPARE(error, QStringLiteral("Nothing to scan"));
}

void TestScanner::cancel() {
    bool completed = false;
    ScanEngine engine({m_dir.path()}, QStringLiteral("job"));
    connect(
        &engine, &ScanEngine::scanCompleted, this,
        [&completed](ScanTree* t) {
            completed = true;
            delete t;
        },
        Qt::DirectConnection);
    engine.cancel();
    engine.start();
    QVERIFY(engine.wait(30000));
    QVERIFY(!completed);
}

QTEST_GUILESS_MAIN(TestScanner)
#include "tst_scanner.moc"
