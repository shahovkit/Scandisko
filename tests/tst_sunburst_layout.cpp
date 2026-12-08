#include "core/app_types.h"
#include "core/file_types.h"
#include "core/scan_tree.h"
#include "i18n/strings.h"
#include "ui/chart/ring_geometry.h"
#include "ui/chart/sunburst_layout.h"
#include <QPointF>
#include <QSet>
#include <QString>
#include <QtTest>
#include <cmath>

using RingGeometry::Pi;

namespace {

// root/
//   movie.mp4                 6000
//   docs/                     2600
//     report.pdf              2000
//     sub/                     600
//       notes.txt              500
//       sub2/                  100
//         deep/                100   (the fourth ring)
//           x.bin              100   (a fifth level: not drawn)
//   song.mp3                  1000
ScanTree sampleTree() {
    ScanTree t;
    const NodeIndex root = t.addNode(NoNode, QStringLiteral("root"), ScanNodeKind::Directory, 0);
    t.addNode(root, QStringLiteral("song.mp3"), ScanNodeKind::File, 1000);
    const NodeIndex docs = t.addNode(root, QStringLiteral("docs"), ScanNodeKind::Directory, 0);
    t.addNode(root, QStringLiteral("movie.mp4"), ScanNodeKind::File, 6000);
    t.addNode(docs, QStringLiteral("report.pdf"), ScanNodeKind::File, 2000);
    const NodeIndex sub = t.addNode(docs, QStringLiteral("sub"), ScanNodeKind::Directory, 0);
    t.addNode(sub, QStringLiteral("notes.txt"), ScanNodeKind::File, 500);
    const NodeIndex sub2 = t.addNode(sub, QStringLiteral("sub2"), ScanNodeKind::Directory, 0);
    const NodeIndex deep = t.addNode(sub2, QStringLiteral("deep"), ScanNodeKind::Directory, 0);
    t.addNode(deep, QStringLiteral("x.bin"), ScanNodeKind::File, 100);
    t.rollUpSizes();
    return t;
}

// The index of the segment named `name`, or -1.
int indexOf(const SunburstLayout& layout, const QString& name) {
    const auto& segs = layout.segments();
    for (int i = 0; i < segs.size(); ++i)
        if (segs[i].name == name) return i;
    return -1;
}

const ArcSegment& seg(const SunburstLayout& layout, const char* name) {
    const ArcSegment* s = layout.segment(indexOf(layout, QString::fromLatin1(name)));
    if (!s) qFatal("no segment %s", name);
    return *s;
}

// A point on a chart centered at (300, 300) at radius `r` and angle `a`
// (0 = 12 o'clock, clockwise; y grows downward).
QPointF at(double r, double a) {
    return {300 + (r * std::sin(a)), 300 - (r * std::cos(a))};
}

bool fuzzy(double a, double b) {
    return std::abs(a - b) < 1e-9;
}

} // namespace

class TestSunburstLayout : public QObject {
    Q_OBJECT

private slots:
    void init() { Strings::instance().setLanguage(QStringLiteral("en")); }

    void nothingToLayOut();
    void centerDisc();
    void ringsShareOutTheirParent();
    void fourRingsAtMost();
    void specialsLeadAndLegend();
    void smallItemsGroup();
    void expandedSmallItems();
    void sizeModes();
    void zeroSizesAreLeftOut();
    void folderColors();
    void hitTest();
    void isRelated();
};

void TestSunburstLayout::nothingToLayOut() {
    SunburstLayout layout;
    layout.build(nullptr, 0, {}, SizeMode::OnDisk);
    QVERIFY(layout.segments().isEmpty());
    QVERIFY(layout.legendKeys().isEmpty());
    QCOMPARE(layout.segment(0), nullptr);
    QCOMPARE(layout.hitTest(QPointF(300, 300), QPointF(300, 300), 1.0), -1);

    const ScanTree t = sampleTree();
    layout.build(&t, NoNode, {}, SizeMode::OnDisk);
    QVERIFY(layout.segments().isEmpty());
}

void TestSunburstLayout::centerDisc() {
    const ScanTree t = sampleTree();
    SunburstLayout layout;
    layout.build(&t, t.root(), {}, SizeMode::OnDisk);
    const ArcSegment* center = layout.segment(0);
    QVERIFY(center);
    QCOMPARE(center->depth, 0);
    QCOMPARE(center->nodeIndex, t.root());
    QCOMPARE(center->name, QStringLiteral("root"));
    QCOMPARE(center->size, 9600);
    QVERIFY(fuzzy(center->startAngle, 0));
    QVERIFY(fuzzy(center->sweepAngle, 2 * Pi));
    QCOMPARE(center->key, ColorKey::Folder);
    QCOMPARE(layout.segment(-1), nullptr);
    QCOMPARE(layout.segment(static_cast<int>(layout.segments().size())), nullptr);
}

void TestSunburstLayout::ringsShareOutTheirParent() {
    const ScanTree t = sampleTree();
    SunburstLayout layout;
    layout.build(&t, t.root(), {}, SizeMode::OnDisk);

    // The first ring goes largest first, from 12 o'clock round the full circle.
    const ArcSegment& movie = seg(layout, "movie.mp4");
    const ArcSegment& docs = seg(layout, "docs");
    const ArcSegment& song = seg(layout, "song.mp3");
    QVERIFY(indexOf(layout, QStringLiteral("movie.mp4")) < indexOf(layout, QStringLiteral("docs")));
    QVERIFY(fuzzy(movie.startAngle, 0));
    QVERIFY(fuzzy(movie.sweepAngle, 2 * Pi * 6000 / 9600));
    QVERIFY(fuzzy(docs.startAngle, movie.sweepAngle));
    QVERIFY(fuzzy(docs.sweepAngle, 2 * Pi * 2600 / 9600));
    QVERIFY(fuzzy(song.startAngle + song.sweepAngle, 2 * Pi));
    QCOMPARE(movie.depth, 1);
    QCOMPARE(movie.parentSeg, 0);
    QCOMPARE(movie.key, ColorKey::Video);
    QVERIFY(!movie.canOpen);
    QVERIFY(docs.canOpen);

    // A folder's children share out its own angle.
    const ArcSegment& report = seg(layout, "report.pdf");
    const ArcSegment& sub = seg(layout, "sub");
    QCOMPARE(report.depth, 2);
    QCOMPARE(report.parentSeg, indexOf(layout, QStringLiteral("docs")));
    QVERIFY(fuzzy(report.startAngle, docs.startAngle));
    QVERIFY(fuzzy(report.sweepAngle, docs.sweepAngle * 2000 / 2600));
    QVERIFY(fuzzy(sub.startAngle + sub.sweepAngle, docs.startAngle + docs.sweepAngle));
    QCOMPARE(layout.value(report), 2000);
}

void TestSunburstLayout::fourRingsAtMost() {
    const ScanTree t = sampleTree();
    SunburstLayout layout;
    layout.build(&t, t.root(), {}, SizeMode::OnDisk);
    QCOMPARE(layout.segments().size(), 9);   // the center and 8 blocks; x.bin is a fifth level
    QCOMPARE(seg(layout, "deep").depth, 4);
    QVERIFY(seg(layout, "deep").canOpen);
    QCOMPARE(indexOf(layout, QStringLiteral("x.bin")), -1);
}

void TestSunburstLayout::specialsLeadAndLegend() {
    ScanTree t;
    const NodeIndex root = t.addNode(NoNode, QStringLiteral("C:\\"), ScanNodeKind::Directory, 0);
    t.addNode(root, QStringLiteral("big.mp4"), ScanNodeKind::File, 5000);
    t.addNode(root, QStringLiteral("[Inaccessible]"), ScanNodeKind::Inaccessible, 50);
    t.addNode(root, QStringLiteral("Free"), ScanNodeKind::FreeSpace, 100);
    t.addNode(root, QStringLiteral("photo.jpg"), ScanNodeKind::File, 800);
    t.rollUpSizes();

    SunburstLayout layout;
    layout.build(&t, root, {}, SizeMode::OnDisk);
    // Free space and [Inaccessible] lead however small they are.
    QCOMPARE(layout.segment(1)->name, QStringLiteral("Free"));
    QCOMPARE(layout.segment(2)->name, QStringLiteral("[Inaccessible]"));
    QCOMPARE(layout.segment(3)->name, QStringLiteral("big.mp4"));
    QCOMPARE(layout.segment(4)->name, QStringLiteral("photo.jpg"));
    // The legend lists the kinds on the rings in ColorKey order, the center's not.
    QCOMPARE(layout.legendKeys(),
             (QVector<ColorKey>{ColorKey::Video, ColorKey::Image, ColorKey::Inaccessible, ColorKey::Free}));
}

void TestSunburstLayout::smallItemsGroup() {
    ScanTree t;
    const NodeIndex root = t.addNode(NoNode, QStringLiteral("root"), ScanNodeKind::Directory, 0);
    t.addNode(root, QStringLiteral("big.bin"), ScanNodeKind::File, 10000);
    for (int i = 0; i < 5; ++i) t.addNode(root, QStringLiteral("tiny%1").arg(i), ScanNodeKind::File, 10);
    t.rollUpSizes();

    SunburstLayout layout;
    layout.build(&t, root, {}, SizeMode::OnDisk);
    QCOMPARE(layout.segments().size(), 3);
    const ArcSegment* group = layout.segment(2);
    QVERIFY(group->isSmallGroup);
    QCOMPARE(group->name, QStringLiteral("5 small items"));
    QCOMPARE(group->smallGroupParent, root);
    QCOMPARE(group->parentSeg, 0);
    QCOMPARE(group->depth, 1);
    QCOMPARE(group->size, 50);
    QCOMPARE(group->key, ColorKey::Other);
    QVERIFY(fuzzy(group->startAngle, layout.segment(1)->sweepAngle));
    QVERIFY(fuzzy(group->startAngle + group->sweepAngle, 2 * Pi));
}

void TestSunburstLayout::expandedSmallItems() {
    ScanTree t;
    const NodeIndex root = t.addNode(NoNode, QStringLiteral("root"), ScanNodeKind::Directory, 0);
    t.addNode(root, QStringLiteral("big.bin"), ScanNodeKind::File, 10000);
    for (int i = 0; i < 5; ++i) t.addNode(root, QStringLiteral("tiny%1").arg(i), ScanNodeKind::File, 10);
    t.rollUpSizes();

    SunburstLayout layout;
    layout.build(&t, root, {root}, SizeMode::OnDisk);
    QCOMPARE(layout.segments().size(), 7);
    for (const ArcSegment& s : layout.segments()) QVERIFY(!s.isSmallGroup);
}

void TestSunburstLayout::sizeModes() {
    // A drive: sized as its capacity, while its files' real sizes add up to more.
    ScanTree t;
    const NodeIndex root = t.addNode(NoNode, QStringLiteral("D:\\"), ScanNodeKind::Directory, 0);
    const NodeIndex a = t.addNode(root, QByteArrayView("a.bin"), ScanNodeKind::File, 100, 900);
    t.addNode(root, QByteArrayView("b.bin"), ScanNodeKind::File, 200, 600);
    t.setSizes(root, 1000, 1000);

    SunburstLayout layout;
    layout.build(&t, root, {}, SizeMode::OnDisk);
    // On disk, the files leave the rest of the drive's circle empty.
    QCOMPARE(layout.segment(1)->nodeIndex, t.nextSibling(a));
    QVERIFY(fuzzy(layout.segment(1)->sweepAngle, 2 * Pi * 200 / 1000));
    QCOMPARE(layout.value(*layout.segment(1)), 200);

    // In real sizes they share out their own sum instead.
    layout.build(&t, root, {}, SizeMode::Logical);
    QCOMPARE(layout.segment(1)->nodeIndex, a);
    QVERIFY(fuzzy(layout.segment(1)->sweepAngle, 2 * Pi * 900 / 1500));
    QCOMPARE(layout.value(*layout.segment(1)), 900);
}

void TestSunburstLayout::zeroSizesAreLeftOut() {
    ScanTree t;
    const NodeIndex root = t.addNode(NoNode, QStringLiteral("root"), ScanNodeKind::Directory, 0);
    t.addNode(root, QStringLiteral("empty.txt"), ScanNodeKind::File, 0);
    t.rollUpSizes();
    SunburstLayout layout;
    layout.build(&t, root, {}, SizeMode::OnDisk);
    QCOMPARE(layout.segments().size(), 1);   // the center only

    t.addNode(root, QStringLiteral("one.txt"), ScanNodeKind::File, 10);
    t.rollUpSizes();
    layout.build(&t, root, {}, SizeMode::OnDisk);
    QCOMPARE(layout.segments().size(), 2);
    QCOMPARE(layout.segment(1)->name, QStringLiteral("one.txt"));
}

void TestSunburstLayout::folderColors() {
    // Folders get lighter with depth and alternate between neighbors.
    const ScanTree t = sampleTree();
    SunburstLayout layout;
    layout.build(&t, t.root(), {}, SizeMode::OnDisk);
    const QSet<QRgb> byDepth{seg(layout, "docs").color.rgb(), seg(layout, "sub").color.rgb(),
                             seg(layout, "sub2").color.rgb(), seg(layout, "deep").color.rgb()};
    QCOMPARE(byDepth.size(), 4);

    ScanTree flat;
    const NodeIndex root = flat.addNode(NoNode, QStringLiteral("root"), ScanNodeKind::Directory, 0);
    for (int i = 0; i < 3; ++i) {
        const NodeIndex f = flat.addNode(root, QStringLiteral("f%1").arg(i), ScanNodeKind::Directory, 0);
        flat.addNode(f, QStringLiteral("x"), ScanNodeKind::File, 300 - (i * 100));
    }
    flat.rollUpSizes();
    layout.build(&flat, root, {}, SizeMode::OnDisk);
    QCOMPARE(seg(layout, "f0").color, seg(layout, "f2").color);
    QVERIFY(seg(layout, "f0").color != seg(layout, "f1").color);
}

void TestSunburstLayout::hitTest() {
    const ScanTree t = sampleTree();
    SunburstLayout layout;
    layout.build(&t, t.root(), {}, SizeMode::OnDisk);
    const QPointF center(300, 300);
    const double docsStart = seg(layout, "docs").startAngle;

    QCOMPARE(layout.hitTest(center, center, 1.0), 0);
    QCOMPARE(layout.hitTest(at(135, 0.01), center, 1.0), indexOf(layout, QStringLiteral("movie.mp4")));
    QCOMPARE(layout.hitTest(at(185, docsStart + 0.01), center, 1.0),
             indexOf(layout, QStringLiteral("report.pdf")));
    QCOMPARE(layout.hitTest(at(265, docsStart + 0.01), center, 1.0), -1);   // nothing that deep there
    QCOMPARE(layout.hitTest(at(185, 0.01), center, 1.0), -1);               // a file has no ring outside it
    QCOMPARE(layout.hitTest(at(105, 1.0), center, 1.0), -1);                // between the disc and ring 1
    QCOMPARE(layout.hitTest(at(290, 1.0), center, 1.0), -1);                // outside the rings
    // Pixels are view-box units times the scale.
    QCOMPARE(layout.hitTest(at(270, 0.01), center, 2.0), indexOf(layout, QStringLiteral("movie.mp4")));
    QCOMPARE(layout.hitTest(center, center, 0.0), -1);
    // Just left of 12 o'clock is the end of the circle, not its start.
    QCOMPARE(layout.hitTest(at(135, -0.01), center, 1.0), indexOf(layout, QStringLiteral("song.mp3")));
}

void TestSunburstLayout::isRelated() {
    const ScanTree t = sampleTree();
    SunburstLayout layout;
    layout.build(&t, t.root(), {}, SizeMode::OnDisk);
    const int docs = indexOf(layout, QStringLiteral("docs"));
    const int report = indexOf(layout, QStringLiteral("report.pdf"));
    const int sub = indexOf(layout, QStringLiteral("sub"));
    const int deep = indexOf(layout, QStringLiteral("deep"));
    const int movie = indexOf(layout, QStringLiteral("movie.mp4"));

    QVERIFY(layout.isRelated(movie, movie));
    QVERIFY(layout.isRelated(docs, report));   // an ancestor of the hovered block
    QVERIFY(layout.isRelated(report, docs));   // a descendant of it
    QVERIFY(layout.isRelated(docs, deep));
    QVERIFY(layout.isRelated(deep, docs));
    QVERIFY(!layout.isRelated(sub, report));   // siblings
    QVERIFY(!layout.isRelated(movie, docs));
}

QTEST_GUILESS_MAIN(TestSunburstLayout)
#include "tst_sunburst_layout.moc"
