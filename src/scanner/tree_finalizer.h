#pragma once

#include "core/scan_tree.h"
#include "scanner/scan_backend.h"
#include <vector>

// A scanned folder or drive, as finishing the tree needs it.
struct ScannedTarget {
    NodeIndex node = NoNode;
    bool driveRoot = false;
    ScanDiskSpace space;   // a drive root's; valid if it could be read
};

// Finishes a tree once every target is listed: rolls the folder sizes up,
// gives each drive root (with its space known) a free-space node and an
// [Inaccessible] node for what the drive holds beyond what was found, and
// sizes it as its capacity; sums several targets into the unnamed `root`;
// then returns the tree's unused room (ScanTree::finishBuilding()).
void finalizeTree(ScanTree& tree, NodeIndex root, const std::vector<ScannedTarget>& targets);
