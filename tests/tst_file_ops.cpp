#include <QStorageInfo>
#include <cstring>
#include <memory>
#include <QtTest>
#include "platform/file_ops.h"
#include "test_util.h"

// FileOps deletes for real, so every test works inside its own temporary
// folder. Trash tests check that the item reached the Recycle Bin and then
// remove it from there again, so runs leave nothing behind.
class TestFileOps : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void deleteFilePermanently();
    void deleteFolderTreePermanently();
    void deleteReadOnlyFile();
    void deleteUnicodeName();
    void deleteTouchesNothingElse();
    void deleteMissingPath();
    void trashFile();
    void trashFolder();

private:
    QString path(const QString& rel) const { return QDir(m_dir->path()).filePath(rel); }
    // Removes the Recycle Bin / Trash entries of `originalPath`; returns how many.
    static int purgeFromTrash(const QString& originalPath);

    std::unique_ptr<QTemporaryDir> m_dir;
};

void TestFileOps::init() {
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());
}

void TestFileOps::cleanup() {
    m_dir.reset();
}

void TestFileOps::deleteFilePermanently() {
    TestUtil::writeFile(QDir(m_dir->path()), QStringLiteral("a.txt"), 10);
    QCOMPARE(FileOps::deletePermanently(path(QStringLiteral("a.txt")), 0), FileOps::Result::Done);
    QVERIFY(!QFileInfo::exists(path(QStringLiteral("a.txt"))));
    QCOMPARE(purgeFromTrash(path(QStringLiteral("a.txt"))), 0);   // not recycled
}

void TestFileOps::deleteFolderTreePermanently() {
    TestUtil::makeSampleTree(QDir(m_dir->path()));
    QCOMPARE(FileOps::deletePermanently(path(QStringLiteral("docs")), 0), FileOps::Result::Done);
    QVERIFY(!QFileInfo::exists(path(QStringLiteral("docs"))));
    QCOMPARE(FileOps::deletePermanently(path(QStringLiteral("empty")), 0), FileOps::Result::Done);
    QVERIFY(!QFileInfo::exists(path(QStringLiteral("empty"))));
}

void TestFileOps::deleteReadOnlyFile() {
    TestUtil::writeFile(QDir(m_dir->path()), QStringLiteral("ro/locked.txt"), 10);
    const QString file = path(QStringLiteral("ro/locked.txt"));
    QVERIFY(QFile::setPermissions(file, QFileDevice::ReadOwner | QFileDevice::ReadUser));
    QCOMPARE(FileOps::deletePermanently(path(QStringLiteral("ro")), 0), FileOps::Result::Done);
    QVERIFY(!QFileInfo::exists(path(QStringLiteral("ro"))));
}

void TestFileOps::deleteUnicodeName() {
    const QString name = QString::fromUtf8("Мой файл 🎵 (1).txt");
    TestUtil::writeFile(QDir(m_dir->path()), name, 10);
    QVERIFY(QFileInfo::exists(path(name)));
    QCOMPARE(FileOps::deletePermanently(path(name), 0), FileOps::Result::Done);
    QVERIFY(!QFileInfo::exists(path(name)));
}

void TestFileOps::deleteTouchesNothingElse() {
    const QDir dir(m_dir->path());
    TestUtil::writeFile(dir, QStringLiteral("a"), 1);
    TestUtil::writeFile(dir, QStringLiteral("a.txt"), 1);
    TestUtil::writeFile(dir, QStringLiteral("ab/inner"), 1);
    QCOMPARE(FileOps::deletePermanently(path(QStringLiteral("a")), 0), FileOps::Result::Done);
    QVERIFY(!QFileInfo::exists(path(QStringLiteral("a"))));
    QVERIFY(QFileInfo::exists(path(QStringLiteral("a.txt"))));
    QVERIFY(QFileInfo::exists(path(QStringLiteral("ab/inner"))));
    QVERIFY(QFileInfo::exists(m_dir->path()));
}

void TestFileOps::deleteMissingPath() {
    const QString missing = path(QStringLiteral("not-there"));
#ifdef Q_OS_WIN
    // The shell can't make an item for a path that doesn't exist.
    QCOMPARE(FileOps::deletePermanently(missing, 0), FileOps::Result::Failed);
    QCOMPARE(FileOps::moveToTrash(missing, 0), FileOps::Result::Failed);
#else
    QCOMPARE(FileOps::deletePermanently(missing, 0), FileOps::Result::Done);
    QCOMPARE(FileOps::moveToTrash(missing, 0), FileOps::Result::Done);
#endif
}

void TestFileOps::trashFile() {
#ifndef Q_OS_WIN
    QSKIP("finding the item in the Trash again is only implemented for Windows");
#endif
    TestUtil::writeFile(QDir(m_dir->path()), QStringLiteral("trash me.txt"), 10);
    const QString file = path(QStringLiteral("trash me.txt"));
    QCOMPARE(FileOps::moveToTrash(file, 0), FileOps::Result::Done);
    QVERIFY(!QFileInfo::exists(file));
    QCOMPARE(purgeFromTrash(file), 1);
}

void TestFileOps::trashFolder() {
#ifndef Q_OS_WIN
    QSKIP("finding the item in the Trash again is only implemented for Windows");
#endif
    TestUtil::makeSampleTree(QDir(m_dir->path()));
    const QString docs = path(QStringLiteral("docs"));
    QCOMPARE(FileOps::moveToTrash(docs, 0), FileOps::Result::Done);
    QVERIFY(!QFileInfo::exists(docs));
    QVERIFY(QFileInfo::exists(path(QStringLiteral("a.bin"))));
    QCOMPARE(purgeFromTrash(docs), 1);
}

int TestFileOps::purgeFromTrash(const QString& originalPath) {
#ifdef Q_OS_WIN
    // Each recycled item is a pair in <drive>\$Recycle.Bin\<user SID>\:
    // $R<id> holds the item and $I<id> its original path. $I layout
    // (Windows 10+): version 2 (8 bytes), size (8), deletion time (8),
    // path length in UTF-16 units with the terminator (4), then the path.
    const QString wanted = QDir::toNativeSeparators(QFileInfo(originalPath).absoluteFilePath());
    // The item itself is gone by now; its folder tells the drive.
    const QStorageInfo volume(QFileInfo(originalPath).absolutePath());
    const QDir bin(QDir(volume.rootPath()).filePath(QStringLiteral("$Recycle.Bin")));
    const QDir::Filters all = QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot;
    int purged = 0;
    for (const QString& sid : bin.entryList(QDir::Dirs | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot)) {
        const QDir userBin(bin.filePath(sid));
        for (const QString& info : userBin.entryList({QStringLiteral("$I*")}, all)) {
            QFile f(userBin.filePath(info));
            if (!f.open(QIODevice::ReadOnly)) continue;
            const QByteArray data = f.readAll();
            f.close();
            if (data.size() < 28 || data.at(0) != 2) continue;
            qint32 length = 0;
            memcpy(&length, data.constData() + 24, sizeof length);
            if (length <= 1 || 28 + qsizetype(length) * 2 > data.size()) continue;
            const QString original = QString::fromUtf16(
                reinterpret_cast<const char16_t*>(data.constData() + 28), length - 1);
            if (original.compare(wanted, Qt::CaseInsensitive) != 0) continue;

            const QString item = userBin.filePath(QStringLiteral("$R") + info.mid(2));
            const QFileInfo itemInfo(item);
            const bool removed = itemInfo.isDir() ? QDir(item).removeRecursively() : QFile::remove(item);
            if (removed && QFile::remove(f.fileName()))
                ++purged;
        }
    }
    return purged;
#else
    Q_UNUSED(originalPath);
    return 0;
#endif
}

QTEST_GUILESS_MAIN(TestFileOps)
#include "tst_file_ops.moc"
