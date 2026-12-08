#include <QSignalSpy>
#include <QtTest>
#include "state/app_state.h"
#include "test_util.h"

using TestUtil::child;

// AppState on a scanned sample folder (see TestUtil::makeSampleTree):
//   root ── a.bin
//        ├─ docs ── readme.txt, big.dat, deep ── inner.txt
//        └─ empty
class TestAppState : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    void scanCompletes();
    void navigateIntoFolderOnly();
    void navigateUpAndBackHistory();
    void navigateBackAtTopDoesNothing();
    void navigateToRoot();
    void navigationClearsExpandedSmallGroups();
    void toggleSmallGroup();
    void setSizeMode();
    void deleteSelectedNode();
    void deleteKeepsOtherSelection();
    void deleteChartRootMovesToParent();
    void deleteDropsRepeatedHistory();
    void cancelAndReset();

private:
    QTemporaryDir m_dir;
    AppState* m_state = nullptr;
    NodeIndex m_root = NoNode, m_a = NoNode, m_docs = NoNode, m_deep = NoNode, m_empty = NoNode;
};

void TestAppState::initTestCase() {
    QVERIFY(m_dir.isValid());
    TestUtil::makeSampleTree(QDir(m_dir.path()));
}

void TestAppState::init() {
    m_state = new AppState;
    m_state->startScan(m_dir.path());
    QCOMPARE(m_state->scanState(), ScanState::Scanning);
    QTRY_COMPARE_WITH_TIMEOUT(m_state->scanState(), ScanState::Completed, 30000);

    const ScanTree* t = m_state->tree();
    QVERIFY(t);
    m_root = t->root();
    m_a = child(*t, m_root, QStringLiteral("a.bin"));
    m_docs = child(*t, m_root, QStringLiteral("docs"));
    m_empty = child(*t, m_root, QStringLiteral("empty"));
    m_deep = child(*t, m_docs, QStringLiteral("deep"));
    QVERIFY(m_a != NoNode && m_docs != NoNode && m_empty != NoNode && m_deep != NoNode);
}

void TestAppState::cleanup() {
    delete m_state;
    m_state = nullptr;
}

void TestAppState::scanCompletes() {
    QCOMPARE(m_state->targetPath(), m_dir.path());
    QCOMPARE(m_state->targetPaths(), QStringList{m_dir.path()});
    QCOMPARE(m_state->targetLabel(), QFileInfo(m_dir.path()).fileName());
    QCOMPARE(m_state->chartRoot(), m_root);
    QCOMPARE(m_state->selectedNode(), NoNode);
    QVERIFY(!m_state->canNavigateBack());
    QCOMPARE(m_state->fileCount(), qint64(4));
    QCOMPARE(m_state->skippedFolders(), 0);
    QVERIFY(m_state->scanError().isEmpty());
    QVERIFY(m_state->scanDurationMs() >= 0);
}

void TestAppState::navigateIntoFolderOnly() {
    QSignalSpy changed(m_state, &AppState::stateChanged);
    m_state->navigateInto(m_a);       // a file
    m_state->navigateInto(NoNode);
    QCOMPARE(m_state->chartRoot(), m_root);
    QCOMPARE(changed.count(), 0);

    m_state->navigateInto(m_docs);
    QCOMPARE(m_state->chartRoot(), m_docs);
    QCOMPARE(changed.count(), 1);
    QVERIFY(m_state->canNavigateBack());

    m_state->navigateInto(m_docs);    // already there
    QCOMPARE(changed.count(), 1);
}

void TestAppState::navigateUpAndBackHistory() {
    m_state->navigateInto(m_docs);
    m_state->navigateInto(m_deep);
    m_state->navigateUp();
    QCOMPARE(m_state->chartRoot(), m_docs);

    // Back retraces every move, the step up included.
    m_state->navigateBack();
    QCOMPARE(m_state->chartRoot(), m_deep);
    m_state->navigateBack();
    QCOMPARE(m_state->chartRoot(), m_docs);
    m_state->navigateBack();
    QCOMPARE(m_state->chartRoot(), m_root);
    QVERIFY(!m_state->canNavigateBack());
}

void TestAppState::navigateBackAtTopDoesNothing() {
    QSignalSpy changed(m_state, &AppState::stateChanged);
    m_state->navigateBack();
    m_state->navigateUp();
    QCOMPARE(m_state->chartRoot(), m_root);
    QCOMPARE(changed.count(), 0);
}

void TestAppState::navigateToRoot() {
    m_state->navigateInto(m_docs);
    m_state->navigateInto(m_deep);
    m_state->navigateToRoot();
    QCOMPARE(m_state->chartRoot(), m_root);
    // Home is remembered like any move.
    m_state->navigateBack();
    QCOMPARE(m_state->chartRoot(), m_deep);
}

void TestAppState::navigationClearsExpandedSmallGroups() {
    m_state->toggleSmallGroup(m_root);
    m_state->navigateInto(m_docs);
    QVERIFY(m_state->expandedSmallGroups().isEmpty());

    m_state->toggleSmallGroup(m_docs);
    m_state->navigateBack();
    QVERIFY(m_state->expandedSmallGroups().isEmpty());
}

void TestAppState::toggleSmallGroup() {
    QSignalSpy changed(m_state, &AppState::stateChanged);
    m_state->toggleSmallGroup(m_docs);
    QVERIFY(m_state->expandedSmallGroups().contains(m_docs));
    m_state->toggleSmallGroup(m_root);
    QCOMPARE(m_state->expandedSmallGroups().size(), 2);
    m_state->toggleSmallGroup(m_docs);
    QCOMPARE(m_state->expandedSmallGroups(), QSet<NodeIndex>{m_root});
    QCOMPARE(changed.count(), 3);
}

void TestAppState::setSizeMode() {
    QSignalSpy changed(m_state, &AppState::stateChanged);
    QCOMPARE(m_state->sizeMode(), SizeMode::OnDisk);
    m_state->setSizeMode(SizeMode::OnDisk);
    QCOMPARE(changed.count(), 0);
    m_state->setSizeMode(SizeMode::Logical);
    QCOMPARE(m_state->sizeMode(), SizeMode::Logical);
    QCOMPARE(changed.count(), 1);
}

void TestAppState::deleteSelectedNode() {
    m_state->selectNode(m_a);
    QSignalSpy changed(m_state, &AppState::stateChanged);
    m_state->deleteNodeFromTree(m_a);
    QCOMPARE(changed.count(), 1);
    // The selection moves to the parent.
    QCOMPARE(m_state->selectedNode(), m_root);
    QCOMPARE(m_state->chartRoot(), m_root);
    QCOMPARE(child(*m_state->tree(), m_root, QStringLiteral("a.bin")), NoNode);
    QCOMPARE(m_state->tree()->logicalSize(m_root), 5350);
    QCOMPARE(m_state->tree()->childCount(m_root), 2u);
}

void TestAppState::deleteKeepsOtherSelection() {
    m_state->selectNode(m_docs);
    m_state->deleteNodeFromTree(m_empty);
    QCOMPARE(m_state->selectedNode(), m_docs);

    // Removing something inside the selection keeps it too.
    m_state->deleteNodeFromTree(m_deep);
    QCOMPARE(m_state->selectedNode(), m_docs);

    m_state->selectNode(NoNode);
    m_state->deleteNodeFromTree(m_a);
    QCOMPARE(m_state->selectedNode(), NoNode);
}

void TestAppState::deleteChartRootMovesToParent() {
    m_state->navigateInto(m_docs);
    m_state->navigateInto(m_deep);
    m_state->selectNode(m_deep);
    m_state->deleteNodeFromTree(m_docs);
    // Shown and remembered folders inside the removed one are gone; the
    // chart shows what is left above it.
    QCOMPARE(m_state->chartRoot(), m_root);
    // A selection inside the removed folder moves to its parent, as does one
    // on the removed folder itself.
    QCOMPARE(m_state->selectedNode(), m_root);
    QVERIFY(!m_state->canNavigateBack());
    QCOMPARE(m_state->tree()->logicalSize(m_root), 1000);
}

void TestAppState::deleteDropsRepeatedHistory() {
    // History: root, docs, root; showing docs.
    m_state->navigateInto(m_docs);
    m_state->navigateToRoot();
    m_state->navigateInto(m_docs);
    m_state->deleteNodeFromTree(m_docs);
    QCOMPARE(m_state->chartRoot(), m_root);
    QVERIFY(!m_state->canNavigateBack());

    // Removing something not on screen keeps the history.
    AppState& s = *m_state;
    s.navigateInto(m_empty);
    s.navigateToRoot();
    s.deleteNodeFromTree(m_a);
    QCOMPARE(s.chartRoot(), m_root);
    s.navigateBack();
    QCOMPARE(s.chartRoot(), m_empty);
}

void TestAppState::cancelAndReset() {
    m_state->navigateInto(m_docs);
    m_state->selectNode(m_deep);
    m_state->resetToIdle();
    QCOMPARE(m_state->scanState(), ScanState::Idle);
    QCOMPARE(m_state->tree(), nullptr);
    QCOMPARE(m_state->chartRoot(), NoNode);
    QCOMPARE(m_state->selectedNode(), NoNode);
    QVERIFY(!m_state->canNavigateBack());

    m_state->startScan(m_dir.path());
    m_state->cancelScan();
    QCOMPARE(m_state->scanState(), ScanState::Idle);

    // Navigation without a tree does nothing.
    m_state->navigateToRoot();
    m_state->navigateBack();
    m_state->navigateUp();
    m_state->deleteNodeFromTree(0);
    QCOMPARE(m_state->chartRoot(), NoNode);
}

QTEST_GUILESS_MAIN(TestAppState)
#include "tst_app_state.moc"
