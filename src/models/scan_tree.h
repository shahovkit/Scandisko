#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>
#include <cstdint>
#include "app_types.h"

using NodeIndex = uint32_t;
static constexpr NodeIndex NoNode = UINT32_MAX;

struct Node {
    uint32_t  nameOffset  = 0;
    uint16_t  nameLength  = 0;
    uint8_t   kind        = static_cast<uint8_t>(ScanNodeKind::File);
    uint8_t   flags       = 1;    // bit 0 = accessible
    int64_t   size        = 0;
    uint32_t  parent      = NoNode;
    uint32_t  firstChild  = NoNode;
    uint32_t  nextSibling = NoNode;
    uint16_t  childCount  = 0;
    uint16_t  _pad        = 0;

    bool accessible() const { return flags & 1; }
    void setAccessible(bool v) { if (v) flags |= 1; else flags &= ~1; }
    ScanNodeKind nodeKind() const { return static_cast<ScanNodeKind>(kind); }
    void setKind(ScanNodeKind k) { kind = static_cast<uint8_t>(k); }
};

static_assert(sizeof(Node) == 32, "Node must be exactly 32 bytes");

class ScanTree {
public:
    ScanTree() = default;

    // Add a node. Returns its NodeIndex.
    NodeIndex addNode(NodeIndex parent, const QString& name, ScanNodeKind kind,
                      int64_t size, bool accessible = true);

    // Prepend a child (used for free-space / inaccessible nodes at top of root).
    NodeIndex prependChild(NodeIndex parent, const QString& name, ScanNodeKind kind,
                           int64_t size, bool accessible = true);

    // Insert a child after a specific sibling.
    NodeIndex insertAfter(NodeIndex parent, NodeIndex afterSibling, const QString& name,
                          ScanNodeKind kind, int64_t size, bool accessible = true);

    // Accessors
    uint32_t nodeCount() const { return static_cast<uint32_t>(m_nodes.size()); }
    const Node& node(NodeIndex idx) const { return m_nodes[idx]; }
    Node& node(NodeIndex idx) { return m_nodes[idx]; }

    QString name(NodeIndex idx) const;
    QString path(NodeIndex idx) const;

    NodeIndex parent(NodeIndex idx) const { return m_nodes[idx].parent; }
    NodeIndex firstChild(NodeIndex idx) const { return m_nodes[idx].firstChild; }
    NodeIndex nextSibling(NodeIndex idx) const { return m_nodes[idx].nextSibling; }
    uint16_t childCount(NodeIndex idx) const { return m_nodes[idx].childCount; }
    ScanNodeKind kind(NodeIndex idx) const { return m_nodes[idx].nodeKind(); }
    int64_t size(NodeIndex idx) const { return m_nodes[idx].size; }
    bool accessible(NodeIndex idx) const { return m_nodes[idx].accessible(); }

    // Inaccessible dirs list (only stored on inaccessible-type nodes)
    void setInaccessibleDirs(NodeIndex idx, const QStringList& dirs);
    QStringList inaccessibleDirs(NodeIndex idx) const;

    // Remove a subtree. Updates ancestor sizes.
    void removeSubtree(NodeIndex idx);

    // JSON serialization
    QJsonObject toJson() const;
    static ScanTree* fromJson(const QJsonObject& obj);

    // Root is always index 0 (if tree is non-empty)
    NodeIndex root() const { return m_nodes.isEmpty() ? NoNode : 0; }

private:
    NodeIndex allocNode(const QString& name, ScanNodeKind kind, int64_t size, bool accessible);

    QVector<Node> m_nodes;
    QByteArray m_names;

    // Sparse map: only inaccessible-type nodes have entries
    QHash<NodeIndex, QStringList> m_inaccessibleDirs;
};
