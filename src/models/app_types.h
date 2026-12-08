#pragma once

enum class ScanState { Idle, Scanning, Building, Completed, Error };
enum class ScanNodeKind { File, Directory, FreeSpace, Inaccessible };
enum class ScanPhase { Scanning, Finalizing };

// Which size the chart is drawn from: the space a file takes on disk, or its
// logical ("real") size.
enum class SizeMode { OnDisk, Logical };
