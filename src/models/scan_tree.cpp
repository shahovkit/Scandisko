#include "scan_tree.h"
#include <QDir>
#include <QJsonArray>
#include <QStack>

NodeIndex ScanTree::allocNode(const QString& name, ScanNodeKind kind, int64_t size, bool accessible) {
    QByteArray utf8 = name.toUtf8();
    uint32_t offset = static_cast<uint32_t>(m_names.size());
    m_names.append(utf8);

    NodeIndex idx = static_cast<NodeIndex>(m_nodes.size());
    Node n;
    n.nameOffset = offset;
    n.nameLength = static_cast<uint16_t>(utf8.size());
    n.setKind(kind);
    n.setAccessible(accessible);
    n.size = size;
    m_nodes.append(n);
    return idx;
}

NodeIndex ScanTree::addNode(NodeIndex parent, const QString& name, ScanNodeKind kind,
                            int64_t size, bool accessible) {
    NodeIndex idx = allocNode(name, kind, size, accessible);
    m_nodes[idx].parent = parent;

    if (parent != NoNode) {
        // Append as last child via sibling chain
        Node& p = m_nodes[parent];
        if (p.firstChild == NoNode) {
            p.firstChild = idx;
        } else {
            // Walk to last sibling
            NodeIndex sib = p.firstChild;
            while (m_nodes[sib].nextSibling != NoNode)
                sib = m_nodes[sib].nextSibling;
            m_nodes[sib].nextSibling = idx;
        }
        p.childCount++;
    }
    return idx;
}

NodeIndex ScanTree::prependChild(NodeIndex parent, const QString& name, ScanNodeKind kind,
                                 int64_t size, bool accessible) {
    NodeIndex idx = allocNode(name, kind, size, accessible);
    m_nodes[idx].parent = parent;

    if (parent != NoNode) {
        Node& p = m_nodes[parent];
        m_nodes[idx].nextSibling = p.firstChild;
        p.firstChild = idx;
        p.childCount++;
    }
    return idx;
}

NodeIndex ScanTree::insertAfter(NodeIndex parent, NodeIndex afterSibling, const QString& name,
                                ScanNodeKind kind, int64_t size, bool accessible) {
    NodeIndex idx = allocNode(name, kind, size, accessible);
    m_nodes[idx].parent = parent;

    if (parent != NoNode) {
        m_nodes[idx].nextSibling = m_nodes[afterSibling].nextSibling;
        m_nodes[afterSibling].nextSibling = idx;
        m_nodes[parent].childCount++;
    }
    return idx;
}

QString ScanTree::name(NodeIndex idx) const {
    const Node& n = m_nodes[idx];
    return QString::fromUtf8(m_names.constData() + n.nameOffset, n.nameLength);
}

QString ScanTree::path(NodeIndex idx) const {
    // Build path by walking parent chain, then joining
    QVector<NodeIndex> chain;
    NodeIndex cur = idx;
    while (cur != NoNode) {
        chain.append(cur);
        cur = m_nodes[cur].parent;
    }

    // Root name is the full root path (e.g. "C:\\" or "/")
    if (chain.isEmpty()) return {};

    QString result = name(chain.last());
    for (int i = chain.size() - 2; i >= 0; --i) {
        if (!result.endsWith('/') && !result.endsWith('\\'))
            result += QDir::separator();
        result += name(chain[i]);
    }
    return result;
}

void ScanTree::setInaccessibleDirs(NodeIndex idx, const QStringList& dirs) {
    if (dirs.isEmpty())
        m_inaccessibleDirs.remove(idx);
    else
        m_inaccessibleDirs[idx] = dirs;
}

QStringList ScanTree::inaccessibleDirs(NodeIndex idx) const {
    return m_inaccessibleDirs.value(idx);
}

void ScanTree::removeSubtree(NodeIndex idx) {
    if (idx == NoNode || idx >= static_cast<NodeIndex>(m_nodes.size())) return;

    NodeIndex parentIdx = m_nodes[idx].parent;
    if (parentIdx == NoNode) return; // Can't remove root

    int64_t removedSize = m_nodes[idx].size;

    // Unlink from parent's child list
    Node& p = m_nodes[parentIdx];
    if (p.firstChild == idx) {
        p.firstChild = m_nodes[idx].nextSibling;
    } else {
        NodeIndex prev = p.firstChild;
        while (prev != NoNode && m_nodes[prev].nextSibling != idx)
            prev = m_nodes[prev].nextSibling;
        if (prev != NoNode)
            m_nodes[prev].nextSibling = m_nodes[idx].nextSibling;
    }
    p.childCount--;

    // Subtract size from all ancestors
    NodeIndex anc = parentIdx;
    while (anc != NoNode) {
        m_nodes[anc].size -= removedSize;
        anc = m_nodes[anc].parent;
    }

    // Mark removed nodes (zero out children links, set size to 0)
    // We can't actually remove from the flat array (indices would shift),
    // so we invalidate the subtree nodes.
    QStack<NodeIndex> toRemove;
    toRemove.push(idx);
    while (!toRemove.isEmpty()) {
        NodeIndex cur = toRemove.pop();
        NodeIndex child = m_nodes[cur].firstChild;
        while (child != NoNode) {
            toRemove.push(child);
            child = m_nodes[child].nextSibling;
        }
        m_nodes[cur].firstChild = NoNode;
        m_nodes[cur].nextSibling = NoNode;
        m_nodes[cur].childCount = 0;
        m_nodes[cur].size = 0;
        m_nodes[cur].parent = NoNode;
        m_inaccessibleDirs.remove(cur);
    }
}

// --- JSON serialization ---

static void serializeNode(const ScanTree& tree, NodeIndex idx, QJsonObject& obj) {
    obj["name"] = tree.name(idx);
    obj["kind"] = static_cast<int>(tree.kind(idx));
    obj["size"] = static_cast<double>(tree.size(idx));
    obj["accessible"] = tree.accessible(idx);

    auto dirs = tree.inaccessibleDirs(idx);
    if (!dirs.isEmpty()) {
        QJsonArray arr;
        for (const auto& d : dirs) arr.append(d);
        obj["inaccessibleDirs"] = arr;
    }

    NodeIndex child = tree.firstChild(idx);
    if (child != NoNode) {
        QJsonArray children;
        while (child != NoNode) {
            QJsonObject childObj;
            serializeNode(tree, child, childObj);
            children.append(childObj);
            child = tree.nextSibling(child);
        }
        obj["children"] = children;
    }
}

QJsonObject ScanTree::toJson() const {
    QJsonObject obj;
    if (m_nodes.isEmpty()) return obj;

    // Store root path directly (root name IS the path for root)
    obj["path"] = path(0);
    serializeNode(*this, 0, obj);
    return obj;
}

static void deserializeNode(ScanTree& tree, NodeIndex parent, const QJsonObject& obj) {
    if (!obj.contains("children")) return;

    const auto arr = obj["children"].toArray();
    for (const auto& val : arr) {
        QJsonObject childObj = val.toObject();
        QString childName = childObj["name"].toString();
        auto childKind = static_cast<ScanNodeKind>(childObj["kind"].toInt());
        int64_t childSize = static_cast<int64_t>(childObj["size"].toDouble());
        bool childAccessible = childObj["accessible"].toBool(true);

        NodeIndex childIdx = tree.addNode(parent, childName, childKind, childSize, childAccessible);

        if (childObj.contains("inaccessibleDirs")) {
            QStringList dirs;
            const auto dirArr = childObj["inaccessibleDirs"].toArray();
            for (const auto& d : dirArr) dirs.append(d.toString());
            tree.setInaccessibleDirs(childIdx, dirs);
        }

        deserializeNode(tree, childIdx, childObj);
    }
}

ScanTree* ScanTree::fromJson(const QJsonObject& obj) {
    auto* tree = new ScanTree();

    QString rootName = obj["name"].toString();
    auto rootKind = static_cast<ScanNodeKind>(obj["kind"].toInt());
    int64_t rootSize = static_cast<int64_t>(obj["size"].toDouble());
    bool rootAccessible = obj["accessible"].toBool(true);

    NodeIndex rootIdx = tree->addNode(NoNode, rootName, rootKind, rootSize, rootAccessible);

    if (obj.contains("inaccessibleDirs")) {
        QStringList dirs;
        const auto dirArr = obj["inaccessibleDirs"].toArray();
        for (const auto& d : dirArr) dirs.append(d.toString());
        tree->setInaccessibleDirs(rootIdx, dirs);
    }

    deserializeNode(*tree, rootIdx, obj);
    return tree;
}
