#pragma once

#include "app_types.h"
#include <QByteArray>
#include <QByteArrayView>
#include <QHash>
#include <QString>
#include <QStringList>
#include <QVector>
#include <cstdint>

using NodeIndex = uint32_t;
static constexpr NodeIndex NoNode = UINT32_MAX;

struct Node {
    uint32_t nameOffset = 0;
    uint16_t nameLength = 0;
    uint8_t kind = static_cast<uint8_t>(ScanNodeKind::File);
    uint8_t flags = 1;    // bit 0 = accessible
    int64_t size = 0;
    uint32_t parent = NoNode;
    uint32_t firstChild = NoNode;
    uint32_t nextSibling = NoNode;
    uint32_t childCount = 0;

    bool accessible() const { return flags & 1; }
    void setAccessible(bool v) {
        if (v)
            flags |= 1;
        else
            flags &= ~1;
    }
    ScanNodeKind nodeKind() const { return static_cast<ScanNodeKind>(kind); }
    void setKind(ScanNodeKind k) { kind = static_cast<uint8_t>(k); }
};

static_assert(sizeof(Node) == 32, "Node must be exactly 32 bytes");

class ScanTree {
public:
    ScanTree() = default;

    // Add a node. Returns its NodeIndex. `size` is the space on disk, which the
    // chart is drawn from; `logicalSize` is the file's real size, which differs
    // for sparse, compressed and small files. Nodes without a separate logical
    // size (folders before rollUpSizes(), free space...) use `size` for both.
    NodeIndex addNode(NodeIndex parent, QByteArrayView utf8Name, ScanNodeKind kind, int64_t size,
                      int64_t logicalSize, bool accessible = true);
    NodeIndex addNode(NodeIndex parent, const QString& name, ScanNodeKind kind, int64_t size,
                      bool accessible = true);

    // Prepend a child (used for free-space / inaccessible nodes at top of root).
    NodeIndex prependChild(NodeIndex parent, const QString& name, ScanNodeKind kind, int64_t size,
                           bool accessible = true);

    // Insert a child after a specific sibling.
    NodeIndex insertAfter(NodeIndex parent, NodeIndex afterSibling, const QString& name, ScanNodeKind kind,
                          int64_t size, bool accessible = true);

    // Accessors
    uint32_t nodeCount() const { return static_cast<uint32_t>(m_nodes.size()); }
    const Node& node(NodeIndex idx) const { return m_nodes[idx]; }
    Node& node(NodeIndex idx) { return m_nodes[idx]; }

    QString name(NodeIndex idx) const;
    // Full path on disk. Starts from the nearest ancestor with a recorded
    // scan root path (setScanRootPath()), else from the root's name.
    QString path(NodeIndex idx) const;

    // Records the full path of a scanned folder or drive. Its name stays short
    // for display ("Music"), while path() of everything inside starts here
    // ("D:\Music\a.mp3").
    void setScanRootPath(NodeIndex idx, const QString& fullPath) { m_scanRootPaths[idx] = fullPath; }

    NodeIndex parent(NodeIndex idx) const { return m_nodes[idx].parent; }
    NodeIndex firstChild(NodeIndex idx) const { return m_nodes[idx].firstChild; }
    NodeIndex nextSibling(NodeIndex idx) const { return m_nodes[idx].nextSibling; }
    uint32_t childCount(NodeIndex idx) const { return m_nodes[idx].childCount; }
    ScanNodeKind kind(NodeIndex idx) const { return m_nodes[idx].nodeKind(); }
    int64_t size(NodeIndex idx) const { return m_nodes[idx].size; }   // on disk
    int64_t logicalSize(NodeIndex idx) const { return m_logicalSize[idx]; }
    bool accessible(NodeIndex idx) const { return m_nodes[idx].accessible(); }

    // Inaccessible dirs list (only stored on inaccessible-type nodes)
    void setInaccessibleDirs(NodeIndex idx, const QStringList& dirs);
    QStringList inaccessibleDirs(NodeIndex idx) const;

    // Adds every node's sizes (both kinds) into its parent, so folders hold the
    // totals of their subtrees. Requires every node to come after its parent in
    // index order, which holds as long as only addNode() has been used.
    void rollUpSizes();

    // Call once the scan has added its last node. Returns the room the arrays
    // grew into but didn't fill (they grow by doubling, so up to half of each)
    // and frees m_lastChild, which only makes building fast. Every operation
    // still works afterwards; appending a child just walks the sibling chain.
    void finishBuilding();

    // Overwrite a node's own sizes (no ancestor update).
    void setSizes(NodeIndex idx, int64_t size, int64_t logicalSize) {
        m_nodes[idx].size = size;
        m_logicalSize[idx] = logicalSize;
    }

    // Remove a subtree. Updates ancestor sizes.
    void removeSubtree(NodeIndex idx);

    // Root is always index 0 (if tree is non-empty)
    NodeIndex root() const { return m_nodes.isEmpty() ? NoNode : 0; }

    // A scan of several drives puts them under an unnamed root.
    bool hasVirtualRoot() const { return !m_nodes.isEmpty() && m_nodes[0].nameLength == 0; }
    // The top folder of a scan: the root, or a drive under the unnamed root.
    // These are never deleted from disk.
    bool isScanRoot(NodeIndex idx) const {
        const NodeIndex p = m_nodes[idx].parent;
        return p == NoNode || (p == 0 && hasVirtualRoot());
    }

private:
    NodeIndex allocNode(QByteArrayView utf8Name, ScanNodeKind kind, int64_t size, int64_t logicalSize,
                        bool accessible);
    void linkAsLastChild(NodeIndex parent, NodeIndex idx);

    QVector<Node> m_nodes;
    QByteArray m_names;

    // Last child of each node (parallel to m_nodes), so appending a child is
    // O(1) instead of a walk along the sibling chain. Kept outside Node to
    // preserve its 32-byte layout. Only kept while building (see
    // finishBuilding()); empty afterwards.
    QVector<NodeIndex> m_lastChild;
    bool m_building = true;

    // Logical ("real") size of each node, parallel to m_nodes; Node::size holds
    // the space on disk. Also kept outside Node for its 32-byte layout.
    QVector<int64_t> m_logicalSize;

    // Sparse map: only inaccessible-type nodes have entries
    QHash<NodeIndex, QStringList> m_inaccessibleDirs;

    // Full paths of the scan roots (one per scanned folder or drive).
    QHash<NodeIndex, QString> m_scanRootPaths;
};
