#pragma once

#include <cstdint>

enum class ScanState : std::uint8_t { Idle, Scanning, Building, Completed, Error };
enum class ScanNodeKind : std::uint8_t { File, Directory, FreeSpace, Inaccessible };
enum class ScanPhase : std::uint8_t { Scanning, Finalizing };

// Which size the chart is drawn from: the space a file takes on disk, or its
// logical ("real") size.
enum class SizeMode : std::uint8_t { OnDisk, Logical };
