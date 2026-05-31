#pragma once

#include <QHash>
#include <QString>

struct ScanNode;

struct TreeIndexes {
    QHash<QString, ScanNode*> nodesByPath;
    QHash<QString, QString> parentByPath; // child path -> parent path
};

TreeIndexes buildIndexes(ScanNode* root);
ScanNode* findNode(const TreeIndexes& indexes, const QString& path);

struct RemoveResult {
    ScanNode* updatedRoot;
    qint64 removedSize;
};

RemoveResult removeNode(ScanNode* root, const QString& targetPath, TreeIndexes& indexes);
