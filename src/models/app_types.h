#pragma once

enum class ChartType { Sunburst };
enum class ScanState { Idle, Scanning, Building, Completed, Error };
enum class ScanNodeKind { File, Directory, FreeSpace, Inaccessible };
enum class ScanPhase { Discovering, Scanning, Finalizing };

// Which size the chart is drawn from: the space a file takes on disk, or its
// logical ("real") size.
enum class SizeMode { OnDisk, Logical };
