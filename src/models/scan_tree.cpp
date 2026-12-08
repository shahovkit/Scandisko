#include "scan_tree.h"
#include <QDir>
#include <QStack>

NodeIndex ScanTree::allocNode(QByteArrayView utf8Name, ScanNodeKind kind, int64_t size,
                             int64_t logicalSize, bool accessible) {
    uint32_t offset = static_cast<uint32_t>(m_names.size());
    m_names.append(utf8Name);

    NodeIndex idx = static_cast<NodeIndex>(m_nodes.size());
    Node n;
    n.nameOffset = offset;
    n.nameLength = static_cast<uint16_t>(utf8Name.size());
    n.setKind(kind);
    n.setAccessible(accessible);
    n.size = size;
    m_nodes.append(n);
    if (m_building)
        m_lastChild.append(NoNode);
    m_logicalSize.append(logicalSize);
    return idx;
}

void ScanTree::linkAsLastChild(NodeIndex parent, NodeIndex idx) {
    m_nodes[idx].parent = parent;
    if (parent == NoNode)
        return;
    Node& p = m_nodes[parent];
    if (p.firstChild == NoNode) {
        p.firstChild = idx;
    } else {
        NodeIndex last;
        if (m_building) {
            last = m_lastChild[parent];
        } else {
            last = p.firstChild;
            while (m_nodes[last].nextSibling != NoNode)
                last = m_nodes[last].nextSibling;
        }
        m_nodes[last].nextSibling = idx;
    }
    if (m_building)
        m_lastChild[parent] = idx;
    p.childCount++;
}

NodeIndex ScanTree::addNode(NodeIndex parent, QByteArrayView utf8Name, ScanNodeKind kind,
                            int64_t size, int64_t logicalSize, bool accessible) {
    NodeIndex idx = allocNode(utf8Name, kind, size, logicalSize, accessible);
    linkAsLastChild(parent, idx);
    return idx;
}

NodeIndex ScanTree::addNode(NodeIndex parent, const QString& name, ScanNodeKind kind,
                            int64_t size, bool accessible) {
    return addNode(parent, QByteArrayView(name.toUtf8()), kind, size, size, accessible);
}

void ScanTree::rollUpSizes() {
    // Walking indices downward folds each subtree completely into a node before
    // that node folds into its parent.
    for (NodeIndex i = nodeCount(); i-- > 0;) {
        const NodeIndex p = m_nodes[i].parent;
        if (p == NoNode) continue;
        m_nodes[p].size += m_nodes[i].size;
        m_logicalSize[p] += m_logicalSize[i];
    }
}

void ScanTree::finishBuilding() {
    m_building = false;
    m_lastChild = QVector<NodeIndex>();   // clear() would keep the capacity
    m_nodes.squeeze();
    m_names.squeeze();
    m_logicalSize.squeeze();
}

NodeIndex ScanTree::prependChild(NodeIndex parent, const QString& name, ScanNodeKind kind,
                                 int64_t size, bool accessible) {
    NodeIndex idx = allocNode(name.toUtf8(), kind, size, size, accessible);
    m_nodes[idx].parent = parent;

    if (parent != NoNode) {
        Node& p = m_nodes[parent];
        if (m_building && p.firstChild == NoNode)
            m_lastChild[parent] = idx;
        m_nodes[idx].nextSibling = p.firstChild;
        p.firstChild = idx;
        p.childCount++;
    }
    return idx;
}

NodeIndex ScanTree::insertAfter(NodeIndex parent, NodeIndex afterSibling, const QString& name,
                                ScanNodeKind kind, int64_t size, bool accessible) {
    NodeIndex idx = allocNode(name.toUtf8(), kind, size, size, accessible);
    m_nodes[idx].parent = parent;

    if (parent != NoNode) {
        m_nodes[idx].nextSibling = m_nodes[afterSibling].nextSibling;
        m_nodes[afterSibling].nextSibling = idx;
        if (m_building && m_lastChild[parent] == afterSibling)
            m_lastChild[parent] = idx;
        m_nodes[parent].childCount++;
    }
    return idx;
}

QString ScanTree::name(NodeIndex idx) const {
    const Node& n = m_nodes[idx];
    return QString::fromUtf8(m_names.constData() + n.nameOffset, n.nameLength);
}

QString ScanTree::path(NodeIndex idx) const {
    // Walk up to the nearest scan root with a recorded path, collecting the
    // names below it, then join them onto that path.
    QVector<NodeIndex> chain;
    QString result;
    bool anchored = false;
    for (NodeIndex cur = idx; cur != NoNode; cur = m_nodes[cur].parent) {
        const auto it = m_scanRootPaths.constFind(cur);
        if (it != m_scanRootPaths.cend()) {
            result = *it;
            anchored = true;
            break;
        }
        chain.append(cur);
    }

    if (!anchored) {
        // Without a recorded path the root's name starts the path (a drive
        // root is named "C:\\" or "/"). A scan of several targets has an
        // unnamed root above them, which is not part of any path.
        if (chain.isEmpty()) return {};
        if (chain.size() > 1 && m_nodes[chain.last()].nameLength == 0)
            chain.removeLast();
        result = name(chain.takeLast());
    }

    for (qsizetype i = chain.size() - 1; i >= 0; --i) {
        if (!result.endsWith(u'/') && !result.endsWith(u'\\'))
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
    int64_t removedLogicalSize = m_logicalSize[idx];

    // Unlink from parent's child list
    Node& p = m_nodes[parentIdx];
    NodeIndex prev = NoNode;
    if (p.firstChild == idx) {
        p.firstChild = m_nodes[idx].nextSibling;
    } else {
        prev = p.firstChild;
        while (prev != NoNode && m_nodes[prev].nextSibling != idx)
            prev = m_nodes[prev].nextSibling;
        if (prev != NoNode)
            m_nodes[prev].nextSibling = m_nodes[idx].nextSibling;
    }
    if (m_building && m_lastChild[parentIdx] == idx)
        m_lastChild[parentIdx] = prev;
    p.childCount--;

    // Subtract size from all ancestors
    NodeIndex anc = parentIdx;
    while (anc != NoNode) {
        m_nodes[anc].size -= removedSize;
        m_logicalSize[anc] -= removedLogicalSize;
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
        if (m_building)
            m_lastChild[cur] = NoNode;
        m_nodes[cur].nextSibling = NoNode;
        m_nodes[cur].childCount = 0;
        m_nodes[cur].size = 0;
        m_logicalSize[cur] = 0;
        m_nodes[cur].parent = NoNode;
        m_inaccessibleDirs.remove(cur);
        m_scanRootPaths.remove(cur);
    }
}
