#pragma once

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QString>
#include <QTemporaryDir>
#include <QtTest>
#include "models/scan_tree.h"

namespace TestUtil {

// Writes `size` bytes to `dir`/`relPath`, creating folders on the way.
inline void writeFile(const QDir& dir, const QString& relPath, qint64 size) {
    const QString full = dir.filePath(relPath);
    QVERIFY(QDir().mkpath(QFileInfo(full).absolutePath()));
    QFile f(full);
    QVERIFY(f.open(QIODevice::WriteOnly));
    QCOMPARE(f.write(QByteArray(size, 'x')), size);
}

// The folder tree the scanner and AppState tests scan:
//   a.bin                 1000
//   docs/readme.txt        300
//   docs/big.dat          5000
//   docs/deep/inner.txt     50
//   empty/
inline void makeSampleTree(const QDir& dir) {
    writeFile(dir, QStringLiteral("a.bin"), 1000);
    writeFile(dir, QStringLiteral("docs/readme.txt"), 300);
    writeFile(dir, QStringLiteral("docs/big.dat"), 5000);
    writeFile(dir, QStringLiteral("docs/deep/inner.txt"), 50);
    QVERIFY(dir.mkpath(QStringLiteral("empty")));
}

// The child of `parent` named `name`, or NoNode.
inline NodeIndex child(const ScanTree& tree, NodeIndex parent, const QString& name) {
    for (NodeIndex c = tree.firstChild(parent); c != NoNode; c = tree.nextSibling(c))
        if (tree.name(c) == name)
            return c;
    return NoNode;
}

// Names of `parent`'s children in sibling order.
inline QStringList childNames(const ScanTree& tree, NodeIndex parent) {
    QStringList names;
    for (NodeIndex c = tree.firstChild(parent); c != NoNode; c = tree.nextSibling(c))
        names << tree.name(c);
    return names;
}

} // namespace TestUtil
