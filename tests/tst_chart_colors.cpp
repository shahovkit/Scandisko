#include "charts/chart_colors.h"
#include "i18n/strings.h"
#include "models/app_types.h"
#include "models/scan_tree.h"
#include <QtTest>
#include <utility>

class TestChartColors : public QObject {
    Q_OBJECT

private slots:
    void init() { Strings::instance().setLanguage(QStringLiteral("en")); }
    void cleanupTestCase() { Strings::instance().setLanguage(QStringLiteral("en")); }

    void formatSize_data();
    void formatSize();
    void fileColorKey_data();
    void fileColorKey();
    void colorKeyByKind();
    void keyLabel();
    void displayName();
    void nodeValue();

    void groupNothingWithoutReference();
    void groupOnDisk();
    void groupLogical();
    void groupSingleSmallItemStays();
    void groupDropsZeroSizeItems();
    void groupNameIsTranslated();
};

void TestChartColors::formatSize_data() {
    QTest::addColumn<qint64>("bytes");
    QTest::addColumn<QString>("text");
    const qint64 KB = 1024, MB = KB * 1024, GB = MB * 1024, TB = GB * 1024, PB = TB * 1024;
    QTest::newRow("negative") << qint64(-5) << "0 B";
    QTest::newRow("zero") << qint64(0) << "0 B";
    QTest::newRow("one byte") << qint64(1) << "1 B";
    QTest::newRow("1023 B") << qint64(1023) << "1023 B";
    QTest::newRow("1 KB") << KB << "1.0 KB";
    QTest::newRow("1.5 KB") << KB * 3 / 2 << "1.5 KB";
    QTest::newRow("99.94 KB") << qint64(99.94 * KB) << "99.9 KB";
    QTest::newRow("100 KB") << 100 * KB << "100 KB";
    QTest::newRow("carry into MB") << MB - 100 << "1.0 MB";
    QTest::newRow("300 MB") << 300 * MB << "300 MB";
    QTest::newRow("4.2 GB") << qint64(4.2 * GB) << "4.2 GB";
    QTest::newRow("438 GB") << 438 * GB << "438 GB";
    QTest::newRow("2 TB") << 2 * TB << "2.0 TB";
    QTest::newRow("1 PB") << PB << "1.0 PB";
    QTest::newRow("past PB") << PB * 1024 << "1024 PB";
}

void TestChartColors::formatSize() {
    QFETCH(qint64, bytes);
    QFETCH(QString, text);
    QCOMPARE(::formatSize(bytes), text);
}

void TestChartColors::fileColorKey_data() {
    QTest::addColumn<QString>("name");
    QTest::addColumn<ColorKey>("key");
    QTest::newRow("video") << "movie.mp4" << ColorKey::Video;
    QTest::newRow("upper case") << "MOVIE.MKV" << ColorKey::Video;
    QTest::newRow("image") << "photo.jpeg" << ColorKey::Image;
    QTest::newRow("audio") << "song.flac" << ColorKey::Audio;
    QTest::newRow("last extension counts") << "backup.tar.gz" << ColorKey::Archive;
    QTest::newRow("disk image") << "vm.vhdx" << ColorKey::Archive;
    QTest::newRow("document") << "report.pdf" << ColorKey::Document;
    QTest::newRow("code") << "main.cpp" << ColorKey::Code;
    // Listed as video and as code; code was added last and wins.
    QTest::newRow("ts is code") << "index.ts" << ColorKey::Code;
    QTest::newRow("executable") << "setup.exe" << ColorKey::Executable;
    QTest::newRow("driver") << "driver.sys" << ColorKey::Executable;
    QTest::newRow("database") << "data.sqlite3" << ColorKey::Database;
    QTest::newRow("font") << "font.woff2" << ColorKey::Font;
    QTest::newRow("unknown") << "notes.xyz" << ColorKey::Other;
    QTest::newRow("no extension") << "Makefile" << ColorKey::Other;
    QTest::newRow("dot file") << ".bashrc" << ColorKey::Other;
    QTest::newRow("trailing dot") << "file." << ColorKey::Other;
    QTest::newRow("pagefile") << "pagefile.sys" << ColorKey::Other;
    QTest::newRow("hiberfil upper") << "HIBERFIL.SYS" << ColorKey::Other;
    QTest::newRow("swapfile") << "swapfile.sys" << ColorKey::Other;
}

void TestChartColors::fileColorKey() {
    QFETCH(QString, name);
    QFETCH(ColorKey, key);
    QCOMPARE(::fileColorKey(name), key);
    QCOMPARE(::colorKey(ScanNodeKind::File, name), key);
}

void TestChartColors::colorKeyByKind() {
    // The kind decides before the name does.
    QCOMPARE(colorKey(ScanNodeKind::Directory, QStringLiteral("movie.mp4")), ColorKey::Folder);
    QCOMPARE(colorKey(ScanNodeKind::FreeSpace, QStringLiteral("Free")), ColorKey::Free);
    QCOMPARE(colorKey(ScanNodeKind::Inaccessible, QStringLiteral("[Inaccessible]")), ColorKey::Inaccessible);
}

void TestChartColors::keyLabel() {
    QCOMPARE(::keyLabel(ColorKey::Folder), QStringLiteral("Folders"));
    QCOMPARE(::keyLabel(ColorKey::Free), QStringLiteral("Free space"));
    QCOMPARE(::keyLabel(ColorKey::Count), QString());
    for (int i = 0; i < static_cast<int>(ColorKey::Count); ++i) {
        const QString label = ::keyLabel(static_cast<ColorKey>(i));
        QVERIFY2(!label.isEmpty() && !label.startsWith(QStringLiteral("legend.")), qPrintable(label));
    }
}

void TestChartColors::displayName() {
    QCOMPARE(::displayName(QStringLiteral("docs"), ScanNodeKind::Directory), QStringLiteral("docs/"));
    QCOMPARE(::displayName(QStringLiteral("a.txt"), ScanNodeKind::File), QStringLiteral("a.txt"));
    QCOMPARE(::displayName(QStringLiteral("Free"), ScanNodeKind::FreeSpace), QStringLiteral("Free"));
}

void TestChartColors::nodeValue() {
    ScanTree t;
    const NodeIndex root = t.addNode(NoNode, QStringLiteral("r"), ScanNodeKind::Directory, 0);
    const NodeIndex f = t.addNode(root, QByteArrayView("f"), ScanNodeKind::File, 4096, 10);
    QCOMPARE(::nodeValue(t, f, SizeMode::OnDisk), qint64(4096));
    QCOMPARE(::nodeValue(t, f, SizeMode::Logical), qint64(10));
}

// Children of the root, sizes on disk / logical:
//   big 900/10, mid 50/500, s1 5/5, s2 3/3
struct GroupSample {
    ScanTree tree;
    NodeIndex root, big, mid, s1, s2;
    GroupSample() {
        root = tree.addNode(NoNode, QStringLiteral("r"), ScanNodeKind::Directory, 0);
        big = tree.addNode(root, QByteArrayView("big"), ScanNodeKind::File, 900, 10);
        mid = tree.addNode(root, QByteArrayView("mid"), ScanNodeKind::Directory, 50, 500);
        s1 = tree.addNode(root, QByteArrayView("s1"), ScanNodeKind::File, 5, 5);
        s2 = tree.addNode(root, QByteArrayView("s2"), ScanNodeKind::File, 3, 3);
    }
};

void TestChartColors::groupNothingWithoutReference() {
    GroupSample s;
    for (const auto& [ref, threshold] : {std::pair<qint64, double>{0, 0.04}, {1000, 0.0}, {-1, 0.5}}) {
        const GroupResult r = groupSmallItems(s.tree, s.root, ref, threshold, SizeMode::OnDisk);
        QCOMPARE(r.significant, (QVector<NodeIndex>{s.big, s.mid, s.s1, s.s2}));
        QVERIFY(!r.hasSmallGroup);
    }
}

void TestChartColors::groupOnDisk() {
    GroupSample s;
    const GroupResult r = groupSmallItems(s.tree, s.root, 1000, 0.04, SizeMode::OnDisk);
    QCOMPARE(r.significant, (QVector<NodeIndex>{s.big, s.mid}));
    QVERIFY(r.hasSmallGroup);
    QCOMPARE(r.smallGroup.count, 2);
    QCOMPARE(r.smallGroup.size, qint64(8));
    QCOMPARE(r.smallGroup.logicalSize, qint64(8));
    QCOMPARE(r.smallGroup.kind, ScanNodeKind::File);
}

void TestChartColors::groupLogical() {
    GroupSample s;
    const GroupResult r = groupSmallItems(s.tree, s.root, 1000, 0.04, SizeMode::Logical);
    QCOMPARE(r.significant, QVector<NodeIndex>{s.mid});
    QVERIFY(r.hasSmallGroup);
    QCOMPARE(r.smallGroup.count, 3);
    // The group carries both sizes whichever mode chose its members.
    QCOMPARE(r.smallGroup.size, qint64(900 + 5 + 3));
    QCOMPARE(r.smallGroup.logicalSize, qint64(10 + 5 + 3));
}

void TestChartColors::groupSingleSmallItemStays() {
    ScanTree t;
    const NodeIndex root = t.addNode(NoNode, QStringLiteral("r"), ScanNodeKind::Directory, 0);
    const NodeIndex a = t.addNode(root, QStringLiteral("a"), ScanNodeKind::File, 500);
    const NodeIndex tiny = t.addNode(root, QStringLiteral("tiny"), ScanNodeKind::File, 1);
    const NodeIndex b = t.addNode(root, QStringLiteral("b"), ScanNodeKind::File, 499);
    const GroupResult r = groupSmallItems(t, root, 1000, 0.04, SizeMode::OnDisk);
    // A lone small item is not grouped; it goes after the others.
    QCOMPARE(r.significant, (QVector<NodeIndex>{a, b, tiny}));
    QVERIFY(!r.hasSmallGroup);
}

void TestChartColors::groupDropsZeroSizeItems() {
    ScanTree t;
    const NodeIndex root = t.addNode(NoNode, QStringLiteral("r"), ScanNodeKind::Directory, 0);
    const NodeIndex a = t.addNode(root, QStringLiteral("a"), ScanNodeKind::File, 1000);
    t.addNode(root, QStringLiteral("empty1"), ScanNodeKind::File, 0);
    t.addNode(root, QStringLiteral("empty2"), ScanNodeKind::File, 0);
    const GroupResult r = groupSmallItems(t, root, 1000, 0.04, SizeMode::OnDisk);
    // Several small items with no size at all are left out entirely.
    QCOMPARE(r.significant, QVector<NodeIndex>{a});
    QVERIFY(!r.hasSmallGroup);
}

void TestChartColors::groupNameIsTranslated() {
    GroupSample s;
    QCOMPARE(groupSmallItems(s.tree, s.root, 1000, 0.04, SizeMode::OnDisk).smallGroup.name,
             QStringLiteral("2 small items"));
    Strings::instance().setLanguage(QStringLiteral("ru"));
    QCOMPARE(groupSmallItems(s.tree, s.root, 1000, 0.04, SizeMode::OnDisk).smallGroup.name,
             QString::fromUtf8("Мелкие элементы: 2"));
}

QTEST_GUILESS_MAIN(TestChartColors)
#include "tst_chart_colors.moc"
