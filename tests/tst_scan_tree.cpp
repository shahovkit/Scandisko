#include <QtTest>
#include "models/scan_tree.h"
#include "test_util.h"

using namespace Qt::StringLiterals;

using TestUtil::childNames;

class TestScanTree : public QObject {
    Q_OBJECT

private slots:
    void emptyTree();
    void addNodeLinksChildrenInOrder();
    void addNodeKeepsBothSizes();
    void namesRoundTripUtf8();
    void prependChild();
    void prependIntoEmptyParentThenAppend();
    void insertAfter();
    void insertAfterLastThenAppend();
    void rollUpSizes();
    void removeSubtreeUpdatesAncestors();
    void removeSubtreeClearsRemovedNodes();
    void removeFirstAndLastChild();
    void removeRootIsIgnored();
    void path();
    void pathUnderSlashRoot();
    void scanRootPath();
    void virtualRoot();
    void isScanRoot();
    void finishBuildingKeepsOperationsWorking();
    void inaccessibleDirs();
};

void TestScanTree::emptyTree() {
    ScanTree t;
    QCOMPARE(t.nodeCount(), 0u);
    QCOMPARE(t.root(), NoNode);
    QVERIFY(!t.hasVirtualRoot());
}

void TestScanTree::addNodeLinksChildrenInOrder() {
    ScanTree t;
    const NodeIndex root = t.addNode(NoNode, QStringLiteral("C:\\"), ScanNodeKind::Directory, 0);
    const NodeIndex a = t.addNode(root, QStringLiteral("a"), ScanNodeKind::File, 10);
    const NodeIndex b = t.addNode(root, QStringLiteral("b"), ScanNodeKind::Directory, 0);
    const NodeIndex c = t.addNode(root, QStringLiteral("c"), ScanNodeKind::File, 30, false);
    const NodeIndex ba = t.addNode(b, QStringLiteral("ba"), ScanNodeKind::File, 5);

    QCOMPARE(root, 0u);
    QCOMPARE(t.root(), root);
    QCOMPARE(t.nodeCount(), 5u);
    QCOMPARE(t.childCount(root), 3u);
    QCOMPARE(t.childCount(b), 1u);
    QCOMPARE(t.firstChild(root), a);
    QCOMPARE(t.nextSibling(a), b);
    QCOMPARE(t.nextSibling(b), c);
    QCOMPARE(t.nextSibling(c), NoNode);
    QCOMPARE(t.parent(a), root);
    QCOMPARE(t.parent(ba), b);
    QCOMPARE(t.parent(root), NoNode);
    QCOMPARE(t.kind(b), ScanNodeKind::Directory);
    QCOMPARE(t.kind(a), ScanNodeKind::File);
    QVERIFY(t.accessible(a));
    QVERIFY(!t.accessible(c));
    QVERIFY(!t.hasVirtualRoot());
}

void TestScanTree::addNodeKeepsBothSizes() {
    ScanTree t;
    const NodeIndex root = t.addNode(NoNode, QStringLiteral("r"), ScanNodeKind::Directory, 0);
    const NodeIndex f = t.addNode(root, QByteArrayView("f"), ScanNodeKind::File, 4096, 100);
    const NodeIndex g = t.addNode(root, QStringLiteral("g"), ScanNodeKind::File, 77);
    QCOMPARE(t.size(f), 4096);
    QCOMPARE(t.logicalSize(f), 100);
    // The QString overload has no separate logical size.
    QCOMPARE(t.size(g), 77);
    QCOMPARE(t.logicalSize(g), 77);

    t.setSizes(f, 1, 2);
    QCOMPARE(t.size(f), 1);
    QCOMPARE(t.logicalSize(f), 2);
    QCOMPARE(t.size(root), 0);   // setSizes leaves ancestors alone
}

void TestScanTree::namesRoundTripUtf8() {
    ScanTree t;
    const QString name = QString::fromUtf8("Привет мир 🎵.txt");
    const NodeIndex root = t.addNode(NoNode, QStringLiteral("r"), ScanNodeKind::Directory, 0);
    const NodeIndex f = t.addNode(root, name, ScanNodeKind::File, 1);
    const NodeIndex g = t.addNode(root, QByteArrayView(name.toUtf8()), ScanNodeKind::File, 1, 1);
    QCOMPARE(t.name(f), name);
    QCOMPARE(t.name(g), name);
    QCOMPARE(t.name(root), QStringLiteral("r"));
}

void TestScanTree::prependChild() {
    ScanTree t;
    const NodeIndex root = t.addNode(NoNode, QStringLiteral("r"), ScanNodeKind::Directory, 0);
    t.addNode(root, QStringLiteral("a"), ScanNodeKind::File, 1);
    t.addNode(root, QStringLiteral("b"), ScanNodeKind::File, 1);
    const NodeIndex free = t.prependChild(root, QStringLiteral("Free"), ScanNodeKind::FreeSpace, 500);

    QCOMPARE(childNames(t, root), (QStringList{u"Free"_s, u"a"_s, u"b"_s}));
    QCOMPARE(t.firstChild(root), free);
    QCOMPARE(t.parent(free), root);
    QCOMPARE(t.childCount(root), 3u);
    QCOMPARE(t.kind(free), ScanNodeKind::FreeSpace);
    QCOMPARE(t.size(free), 500);
    QCOMPARE(t.logicalSize(free), 500);
    QCOMPARE(t.size(root), 0);   // no ancestor update
}

void TestScanTree::prependIntoEmptyParentThenAppend() {
    ScanTree t;
    const NodeIndex root = t.addNode(NoNode, QStringLiteral("r"), ScanNodeKind::Directory, 0);
    t.prependChild(root, QStringLiteral("first"), ScanNodeKind::File, 1);
    t.addNode(root, QStringLiteral("second"), ScanNodeKind::File, 1);
    QCOMPARE(childNames(t, root), (QStringList{u"first"_s, u"second"_s}));
}

void TestScanTree::insertAfter() {
    ScanTree t;
    const NodeIndex root = t.addNode(NoNode, QStringLiteral("r"), ScanNodeKind::Directory, 0);
    const NodeIndex a = t.addNode(root, QStringLiteral("a"), ScanNodeKind::File, 1);
    t.addNode(root, QStringLiteral("b"), ScanNodeKind::File, 1);
    const NodeIndex x = t.insertAfter(root, a, QStringLiteral("x"), ScanNodeKind::Inaccessible, 9, false);

    QCOMPARE(childNames(t, root), (QStringList{u"a"_s, u"x"_s, u"b"_s}));
    QCOMPARE(t.parent(x), root);
    QCOMPARE(t.childCount(root), 3u);
    QVERIFY(!t.accessible(x));
    QCOMPARE(t.kind(x), ScanNodeKind::Inaccessible);
}

void TestScanTree::insertAfterLastThenAppend() {
    ScanTree t;
    const NodeIndex root = t.addNode(NoNode, QStringLiteral("r"), ScanNodeKind::Directory, 0);
    const NodeIndex a = t.addNode(root, QStringLiteral("a"), ScanNodeKind::File, 1);
    t.insertAfter(root, a, QStringLiteral("x"), ScanNodeKind::File, 1);
    t.addNode(root, QStringLiteral("b"), ScanNodeKind::File, 1);
    QCOMPARE(childNames(t, root), (QStringList{u"a"_s, u"x"_s, u"b"_s}));
}

void TestScanTree::rollUpSizes() {
    ScanTree t;
    const NodeIndex root = t.addNode(NoNode, QStringLiteral("r"), ScanNodeKind::Directory, 0);
    const NodeIndex d = t.addNode(root, QByteArrayView("d"), ScanNodeKind::Directory, 0, 0);
    const NodeIndex dd = t.addNode(d, QByteArrayView("dd"), ScanNodeKind::Directory, 0, 0);
    t.addNode(root, QByteArrayView("f1"), ScanNodeKind::File, 4096, 10);
    t.addNode(d, QByteArrayView("f2"), ScanNodeKind::File, 8192, 5000);
    t.addNode(dd, QByteArrayView("f3"), ScanNodeKind::File, 4096, 1);
    t.rollUpSizes();

    QCOMPARE(t.size(dd), 4096);
    QCOMPARE(t.logicalSize(dd), 1);
    QCOMPARE(t.size(d), 8192 + 4096);
    QCOMPARE(t.logicalSize(d), 5000 + 1);
    QCOMPARE(t.size(root), 4096 + 8192 + 4096);
    QCOMPARE(t.logicalSize(root), 10 + 5000 + 1);
}

// r ── d ── dd ── f3
//   │    └─ f2
//   └─ f1
static ScanTree rolledUpSample(NodeIndex& d, NodeIndex& dd, NodeIndex& f2, NodeIndex& f3) {
    ScanTree t;
    const NodeIndex root = t.addNode(NoNode, QStringLiteral("r"), ScanNodeKind::Directory, 0);
    d = t.addNode(root, QByteArrayView("d"), ScanNodeKind::Directory, 0, 0);
    dd = t.addNode(d, QByteArrayView("dd"), ScanNodeKind::Directory, 0, 0);
    t.addNode(root, QByteArrayView("f1"), ScanNodeKind::File, 100, 10);
    f2 = t.addNode(d, QByteArrayView("f2"), ScanNodeKind::File, 200, 20);
    f3 = t.addNode(dd, QByteArrayView("f3"), ScanNodeKind::File, 400, 40);
    t.rollUpSizes();
    return t;
}

void TestScanTree::removeSubtreeUpdatesAncestors() {
    NodeIndex d, dd, f2, f3;
    ScanTree t = rolledUpSample(d, dd, f2, f3);
    t.removeSubtree(dd);

    QCOMPARE(t.size(d), 200);
    QCOMPARE(t.logicalSize(d), 20);
    QCOMPARE(t.size(t.root()), 300);
    QCOMPARE(t.logicalSize(t.root()), 30);
    QCOMPARE(t.childCount(d), 1u);
    QCOMPARE(childNames(t, d), QStringList{u"f2"_s});
    QCOMPARE(t.nodeCount(), 6u);   // the array keeps the removed nodes
}

void TestScanTree::removeSubtreeClearsRemovedNodes() {
    NodeIndex d, dd, f2, f3;
    ScanTree t = rolledUpSample(d, dd, f2, f3);
    t.removeSubtree(d);

    for (NodeIndex n : {d, dd, f2, f3}) {
        QCOMPARE(t.parent(n), NoNode);
        QCOMPARE(t.firstChild(n), NoNode);
        QCOMPARE(t.nextSibling(n), NoNode);
        QCOMPARE(t.childCount(n), 0u);
        QCOMPARE(t.size(n), 0);
        QCOMPARE(t.logicalSize(n), 0);
    }
    QCOMPARE(childNames(t, t.root()), QStringList{u"f1"_s});
    QCOMPARE(t.size(t.root()), 100);
}

void TestScanTree::removeFirstAndLastChild() {
    ScanTree t;
    const NodeIndex root = t.addNode(NoNode, QStringLiteral("r"), ScanNodeKind::Directory, 0);
    const NodeIndex a = t.addNode(root, QStringLiteral("a"), ScanNodeKind::File, 1);
    t.addNode(root, QStringLiteral("b"), ScanNodeKind::File, 2);
    const NodeIndex c = t.addNode(root, QStringLiteral("c"), ScanNodeKind::File, 4);

    t.removeSubtree(c);
    // Appending after removing the last child links behind the new last one.
    t.addNode(root, QStringLiteral("d"), ScanNodeKind::File, 8);
    QCOMPARE(childNames(t, root), (QStringList{u"a"_s, u"b"_s, u"d"_s}));

    t.removeSubtree(a);
    QCOMPARE(childNames(t, root), (QStringList{u"b"_s, u"d"_s}));
    QCOMPARE(t.childCount(root), 2u);
    // Sizes were never rolled up, so subtracting leaves the root negative.
    QCOMPARE(t.size(root), -5);
}

void TestScanTree::removeRootIsIgnored() {
    NodeIndex d, dd, f2, f3;
    ScanTree t = rolledUpSample(d, dd, f2, f3);
    t.removeSubtree(t.root());
    t.removeSubtree(NoNode);
    t.removeSubtree(1000);
    QCOMPARE(t.size(t.root()), 700);
    QCOMPARE(t.childCount(t.root()), 2u);
}

void TestScanTree::path() {
    const QString sep = QDir::separator();
    ScanTree t;
    const NodeIndex root = t.addNode(NoNode, QStringLiteral("C:\\"), ScanNodeKind::Directory, 0);
    const NodeIndex win = t.addNode(root, QStringLiteral("Windows"), ScanNodeKind::Directory, 0);
    const NodeIndex sys = t.addNode(win, QStringLiteral("System32"), ScanNodeKind::Directory, 0);
    const NodeIndex dll = t.addNode(sys, QStringLiteral("x.dll"), ScanNodeKind::File, 1);

    QCOMPARE(t.path(root), QStringLiteral("C:\\"));
    // No second separator after a root that ends in one.
    QCOMPARE(t.path(win), QStringLiteral("C:\\Windows"));
    QCOMPARE(t.path(dll), QStringLiteral("C:\\Windows") + sep + u"System32"_s + sep + u"x.dll"_s);

    // Without a recorded scan root path, the root's name starts the path.
    ScanTree f;
    const NodeIndex froot = f.addNode(NoNode, QStringLiteral("Music"), ScanNodeKind::Directory, 0);
    const NodeIndex song = f.addNode(froot, QStringLiteral("a.mp3"), ScanNodeKind::File, 1);
    QCOMPARE(f.path(song), QStringLiteral("Music") + sep + u"a.mp3"_s);
}

void TestScanTree::scanRootPath() {
    const QString sep = QDir::separator();
    ScanTree t;
    const NodeIndex root = t.addNode(NoNode, QStringLiteral("Music"), ScanNodeKind::Directory, 0);
    const NodeIndex album = t.addNode(root, QStringLiteral("Album"), ScanNodeKind::Directory, 0);
    const NodeIndex song = t.addNode(album, QStringLiteral("a.mp3"), ScanNodeKind::File, 1);
    t.setScanRootPath(root, QStringLiteral("D:\\Users\\me\\Music"));

    QCOMPARE(t.name(root), QStringLiteral("Music"));   // the display name stays short
    QCOMPARE(t.path(root), QStringLiteral("D:\\Users\\me\\Music"));
    QCOMPARE(t.path(song), QStringLiteral("D:\\Users\\me\\Music") + sep + u"Album"_s + sep + u"a.mp3"_s);

    // Under the unnamed root of a scan of several targets.
    ScanTree m;
    const NodeIndex v = m.addNode(NoNode, QString(), ScanNodeKind::Directory, 0);
    const NodeIndex music = m.addNode(v, QStringLiteral("Music"), ScanNodeKind::Directory, 0);
    const NodeIndex games = m.addNode(v, QStringLiteral("Games"), ScanNodeKind::Directory, 0);
    const NodeIndex track = m.addNode(music, QStringLiteral("t.flac"), ScanNodeKind::File, 1);
    const NodeIndex save = m.addNode(games, QStringLiteral("save"), ScanNodeKind::File, 1);
    m.setScanRootPath(music, QStringLiteral("/home/me/Music"));
    m.setScanRootPath(games, QStringLiteral("/"));
    QCOMPARE(m.path(v), QString());
    QCOMPARE(m.path(track), QStringLiteral("/home/me/Music") + sep + u"t.flac"_s);
    QCOMPARE(m.path(save), QStringLiteral("/save"));   // no doubled separator

    // Removing a scan root forgets its path.
    m.removeSubtree(music);
    QCOMPARE(m.path(music), QStringLiteral("Music"));
}

void TestScanTree::pathUnderSlashRoot() {
    ScanTree t;
    const NodeIndex root = t.addNode(NoNode, QStringLiteral("/"), ScanNodeKind::Directory, 0);
    const NodeIndex usr = t.addNode(root, QStringLiteral("usr"), ScanNodeKind::Directory, 0);
    QCOMPARE(t.path(usr), QStringLiteral("/usr"));
}

void TestScanTree::virtualRoot() {
    const QString sep = QDir::separator();
    ScanTree t;
    const NodeIndex root = t.addNode(NoNode, QString(), ScanNodeKind::Directory, 0);
    const NodeIndex c = t.addNode(root, QStringLiteral("C:\\"), ScanNodeKind::Directory, 0);
    const NodeIndex d = t.addNode(root, QStringLiteral("D:\\"), ScanNodeKind::Directory, 0);
    const NodeIndex games = t.addNode(d, QStringLiteral("Games"), ScanNodeKind::Directory, 0);
    const NodeIndex save = t.addNode(games, QStringLiteral("save"), ScanNodeKind::File, 1);

    QVERIFY(t.hasVirtualRoot());
    QCOMPARE(t.path(root), QString());
    QCOMPARE(t.path(c), QStringLiteral("C:\\"));
    QCOMPARE(t.path(games), QStringLiteral("D:\\Games"));
    QCOMPARE(t.path(save), QStringLiteral("D:\\Games") + sep + u"save"_s);
}

void TestScanTree::isScanRoot() {
    ScanTree single;
    const NodeIndex r = single.addNode(NoNode, QStringLiteral("C:\\"), ScanNodeKind::Directory, 0);
    const NodeIndex sub = single.addNode(r, QStringLiteral("sub"), ScanNodeKind::Directory, 0);
    const NodeIndex subsub = single.addNode(sub, QStringLiteral("subsub"), ScanNodeKind::Directory, 0);
    QVERIFY(single.isScanRoot(r));
    QVERIFY(!single.isScanRoot(sub));
    QVERIFY(!single.isScanRoot(subsub));

    ScanTree multi;
    const NodeIndex v = multi.addNode(NoNode, QString(), ScanNodeKind::Directory, 0);
    const NodeIndex c = multi.addNode(v, QStringLiteral("C:\\"), ScanNodeKind::Directory, 0);
    const NodeIndex d = multi.addNode(v, QStringLiteral("D:\\"), ScanNodeKind::Directory, 0);
    const NodeIndex inC = multi.addNode(c, QStringLiteral("x"), ScanNodeKind::File, 1);
    QVERIFY(multi.isScanRoot(v));
    QVERIFY(multi.isScanRoot(c));
    QVERIFY(multi.isScanRoot(d));
    QVERIFY(!multi.isScanRoot(inC));
}

void TestScanTree::finishBuildingKeepsOperationsWorking() {
    ScanTree t;
    const NodeIndex root = t.addNode(NoNode, QStringLiteral("r"), ScanNodeKind::Directory, 0);
    const NodeIndex a = t.addNode(root, QByteArrayView("a"), ScanNodeKind::File, 1, 1);
    const NodeIndex b = t.addNode(root, QByteArrayView("b"), ScanNodeKind::File, 2, 2);
    t.rollUpSizes();
    t.finishBuilding();

    QCOMPARE(t.name(a), QStringLiteral("a"));
    QCOMPARE(t.size(root), 3);

    t.addNode(root, QStringLiteral("c"), ScanNodeKind::File, 4);
    t.prependChild(root, QStringLiteral("Free"), ScanNodeKind::FreeSpace, 8);
    t.insertAfter(root, a, QStringLiteral("x"), ScanNodeKind::File, 16);
    QCOMPARE(childNames(t, root), (QStringList{u"Free"_s, u"a"_s, u"x"_s, u"b"_s, u"c"_s}));
    QCOMPARE(t.childCount(root), 5u);

    t.removeSubtree(b);
    QCOMPARE(childNames(t, root), (QStringList{u"Free"_s, u"a"_s, u"x"_s, u"c"_s}));
    QCOMPARE(t.size(root), 1);
    t.addNode(root, QStringLiteral("d"), ScanNodeKind::File, 1);
    QCOMPARE(childNames(t, root), (QStringList{u"Free"_s, u"a"_s, u"x"_s, u"c"_s, u"d"_s}));
}

void TestScanTree::inaccessibleDirs() {
    ScanTree t;
    const NodeIndex root = t.addNode(NoNode, QStringLiteral("C:\\"), ScanNodeKind::Directory, 0);
    const NodeIndex inacc = t.addNode(root, QStringLiteral("[Inaccessible]"),
                                      ScanNodeKind::Inaccessible, 10, false);
    QVERIFY(t.inaccessibleDirs(inacc).isEmpty());

    const QStringList dirs{QStringLiteral("C:\\System Volume Information"), QStringLiteral("C:\\x")};
    t.setInaccessibleDirs(inacc, dirs);
    QCOMPARE(t.inaccessibleDirs(inacc), dirs);
    QVERIFY(t.inaccessibleDirs(root).isEmpty());

    t.setInaccessibleDirs(inacc, {});
    QVERIFY(t.inaccessibleDirs(inacc).isEmpty());

    t.setInaccessibleDirs(inacc, dirs);
    t.removeSubtree(inacc);
    QVERIFY(t.inaccessibleDirs(inacc).isEmpty());
}

QTEST_GUILESS_MAIN(TestScanTree)
#include "tst_scan_tree.moc"
