#pragma once

enum class ChartType { Sunburst };
enum class ScanState { Idle, Scanning, Building, Completed, Error };
enum class AppThemeMode { Dark, Light };
enum class ColorMode { Category, Size, Random };
enum class ScanNodeKind { File, Directory, FreeSpace, Inaccessible };
enum class ScanPhase { Discovering, Scanning, Finalizing };
