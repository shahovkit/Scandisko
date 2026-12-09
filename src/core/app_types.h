#pragma once

#include <cstdint>

enum class ScanState : std::uint8_t { Idle, Scanning, Building, Completed, Error };
enum class ScanNodeKind : std::uint8_t { File, Directory, FreeSpace, Inaccessible };
enum class ScanPhase : std::uint8_t { Scanning, Finalizing };
