#include "tree_utils.h"
#include "models/scan_node.h"
#include <QStack>

TreeIndexes buildIndexes(ScanNode* root) {
    TreeIndexes idx;
    if (!root) return idx;

    struct Entry { ScanNode* node; QString parentPath; };
    QStack<Entry> stack;
    stack.push({root, QString()});

    while (!stack.isEmpty()) {
        auto entry = stack.pop();
        idx.nodesByPath[entry.node->path] = entry.node;
        idx.parentByPath[entry.node->path] = entry.parentPath;

        for (auto* child : entry.node->children) {
            stack.push({child, entry.node->path});
        }
    }
    return idx;
}

ScanNode* findNode(const TreeIndexes& indexes, const QString& path) {
    return indexes.nodesByPath.value(path, nullptr);
}

static void removeFromIndexes(ScanNode* node, TreeIndexes& indexes) {
    QStack<ScanNode*> stack;
    stack.push(node);
    while (!stack.isEmpty()) {
        auto* current = stack.pop();
        indexes.nodesByPath.remove(current->path);
        indexes.parentByPath.remove(current->path);
        for (auto* child : current->children)
            stack.push(child);
    }
}

RemoveResult removeNode(ScanNode* root, const QString& targetPath, TreeIndexes& indexes) {
    auto* targetNode = indexes.nodesByPath.value(targetPath, nullptr);
    if (!targetNode) return {root, 0};

    qint64 removedSize = targetNode->size;
    QString parentPath = indexes.parentByPath.value(targetPath);
    if (parentPath.isEmpty()) return {root, 0};

    auto* parentNode = indexes.nodesByPath.value(parentPath, nullptr);
    if (!parentNode) return {root, 0};

    // Remove from parent's children
    for (int i = 0; i < parentNode->children.size(); ++i) {
        if (parentNode->children[i]->path == targetPath) {
            parentNode->children.removeAt(i);
            break;
        }
    }

    // Remove descendants from indexes
    removeFromIndexes(targetNode, indexes);

    // Walk up ancestors and subtract size
    QString currentPath = parentPath;
    while (!currentPath.isEmpty()) {
        auto* ancestor = indexes.nodesByPath.value(currentPath, nullptr);
        if (ancestor) ancestor->size -= removedSize;
        currentPath = indexes.parentByPath.value(currentPath);
    }

    // Delete the removed subtree
    delete targetNode;

    return {root, removedSize};
}
