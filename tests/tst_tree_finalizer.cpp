#include "core/app_types.h"
#include "core/scan_tree.h"
#include "scanner/scan_backend.h"
#include "scanner/tree_finalizer.h"
#include "test_util.h"
#include <QtTest>
#include <vector>

using namespace Qt::StringLiterals;

using TestUtil::childNames;

namespace {

ScanDiskSpace space(qint64 total, qint64 free) {
    ScanDiskSpace s;
    s.valid = true;
    s.total = total;
    s.free = free;
    return s;
}

// A drive root holding 300 bytes on disk (100 + 200) and 350 real bytes.
NodeIndex addDrive(ScanTree& t, NodeIndex parent, const QString& name) {
    const NodeIndex drive = t.addNode(parent, name, ScanNodeKind::Directory, 0);
    t.addNode(drive, QByteArrayView("a.bin"), ScanNodeKind::File, 100, 150);
    const NodeIndex dir = t.addNode(drive, QByteArrayView("dir"), ScanNodeKind::Directory, 0, 0);
    t.addNode(dir, QByteArrayView("b.bin"), ScanNodeKind::File, 200, 200);
    return drive;
}

} // namespace

// finalizeTree() on hand-built trees: the drive-root branch needs no real drive.
class TestTreeFinalizer : public QObject {
    Q_OBJECT

private slots:
    void folderTarget();
    void driveRootGetsFreeAndInaccessible();
    void inaccessibleNeverNegative();
    void driveWithoutSpaceIsLeftAlone();
    void severalTargetsSumIntoTheRoot();
};

void TestTreeFinalizer::folderTarget() {
    ScanTree t;
    const NodeIndex root = addDrive(t, NoNode, u"folder"_s);
    finalizeTree(t, root, {{root, false, space(1000, 500)}});
    // Sizes roll up; a folder gets no free-space or [Inaccessible] node.
    QCOMPARE(childNames(t, root), (QStringList{u"a.bin"_s, u"dir"_s}));
    QCOMPARE(t.size(root), 300);
    QCOMPARE(t.logicalSize(root), 350);
}

void TestTreeFinalizer::driveRootGetsFreeAndInaccessible() {
    ScanTree t;
    const NodeIndex root = addDrive(t, NoNode, u"C:\\"_s);
    finalizeTree(t, root, {{root, true, space(1000, 500)}});

    // They lead the drive's children: free space, then what the scan couldn't
    // see (500 used, 300 found).
    QCOMPARE(childNames(t, root), (QStringList{u"Free"_s, u"[Inaccessible]"_s, u"a.bin"_s, u"dir"_s}));
    const NodeIndex free = t.firstChild(root);
    const NodeIndex inaccessible = t.nextSibling(free);
    QCOMPARE(t.kind(free), ScanNodeKind::FreeSpace);
    QCOMPARE(t.size(free), 500);
    QVERIFY(t.accessible(free));
    QCOMPARE(t.kind(inaccessible), ScanNodeKind::Inaccessible);
    QCOMPARE(t.size(inaccessible), 200);
    QVERIFY(!t.accessible(inaccessible));
    // The drive is sized as its capacity in both size modes.
    QCOMPARE(t.size(root), 1000);
    QCOMPARE(t.logicalSize(root), 1000);
}

void TestTreeFinalizer::inaccessibleNeverNegative() {
    // Found more than the drive reports used (e.g. compressed files counted
    // at their full allocation): nothing is inaccessible.
    ScanTree t;
    const NodeIndex root = addDrive(t, NoNode, u"C:\\"_s);
    finalizeTree(t, root, {{root, true, space(1000, 900)}});
    const NodeIndex inaccessible = t.nextSibling(t.firstChild(root));
    QCOMPARE(t.kind(inaccessible), ScanNodeKind::Inaccessible);
    QCOMPARE(t.size(inaccessible), 0);
}

void TestTreeFinalizer::driveWithoutSpaceIsLeftAlone() {
    ScanTree t;
    const NodeIndex root = addDrive(t, NoNode, u"C:\\"_s);
    finalizeTree(t, root, {{root, true, ScanDiskSpace{}}});
    QCOMPARE(childNames(t, root), (QStringList{u"a.bin"_s, u"dir"_s}));
    QCOMPARE(t.size(root), 300);
}

void TestTreeFinalizer::severalTargetsSumIntoTheRoot() {
    ScanTree t;
    const NodeIndex root = t.addNode(NoNode, QString(), ScanNodeKind::Directory, 0);
    const NodeIndex c = addDrive(t, root, u"C:\\"_s);
    const NodeIndex folder = addDrive(t, root, u"folder"_s);
    finalizeTree(t, root, {{c, true, space(1000, 500)}, {folder, false, ScanDiskSpace{}}});
    QCOMPARE(t.size(c), 1000);
    QCOMPARE(t.size(folder), 300);
    QCOMPARE(t.size(root), 1300);
    QCOMPARE(t.logicalSize(root), 1000 + 350);
}

QTEST_GUILESS_MAIN(TestTreeFinalizer)
#include "tst_tree_finalizer.moc"
