#include "scanner/tree_finalizer.h"
#include "core/app_types.h"
#include "core/scan_tree.h"
#include <QString>
#include <algorithm>
#include <vector>

namespace {

// Free space and [Inaccessible] lead the drive's children; the drive is sized
// as its capacity, with no separate real size to show for it.
void addDriveSpace(ScanTree& tree, const ScannedTarget& t) {
    const qint64 scannedSize = tree.size(t.node);
    const qint64 occupied = t.space.total - t.space.free;

    const NodeIndex freeIdx =
        tree.prependChild(t.node, QStringLiteral("Free"), ScanNodeKind::FreeSpace, t.space.free, true);

    qint64 inaccessibleSize = std::max(occupied - scannedSize, qint64(0));
    inaccessibleSize = std::min(inaccessibleSize, occupied);
    tree.insertAfter(t.node, freeIdx, QStringLiteral("[Inaccessible]"), ScanNodeKind::Inaccessible,
                     inaccessibleSize, false);

    tree.setSizes(t.node, t.space.total, t.space.total);
}

} // namespace

void finalizeTree(ScanTree& tree, NodeIndex root, const std::vector<ScannedTarget>& targets) {
    // Every node so far was added after its parent, which rollUpSizes() relies on.
    tree.rollUpSizes();

    for (const ScannedTarget& t : targets)
        if (t.driveRoot && t.space.valid) addDriveSpace(tree, t);

    // Several targets: the unnamed root is the sum of its drives.
    if (targets.size() > 1) {
        qint64 size = 0, logical = 0;
        for (const ScannedTarget& t : targets) {
            size += tree.size(t.node);
            logical += tree.logicalSize(t.node);
        }
        tree.setSizes(root, size, logical);
    }

    // No more nodes: return the arrays' unused room (about 30 MB on a
    // 600k-item drive) before the tree is handed to the results.
    tree.finishBuilding();
}
