cmake_minimum_required(VERSION 3.16)
project(Scandisko VERSION 1.0.0 LANGUAGES CXX)
if(APPLE)
    # The title bar integration is Objective-C++ (src/platform/mac_window.mm).
    enable_language(OBJCXX)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
# compile_commands.json for clang-tidy, clangd and the other tools.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake)
include(CompilerWarnings)

option(SCANDISKO_BUILD_TESTS "Build the Qt Test suite (needs Qt6::Test)" ON)
# Developer tools (the endless scan). Off by default: release and static builds
# contain no trace of them.
option(SCANDISKO_DEV_TOOLS "Build the developer tools (endless scan)" OFF)
if(SCANDISKO_DEV_TOOLS)
    add_compile_definitions(SCANDISKO_DEV_TOOLS)
endif()

# ---------------------------------------------------------------------------
# Build requirements — enforced at configure time.
# Edit the version floors/ceilings here; CMake aborts with a clear message
# if a dependency falls outside the supported range.
# ---------------------------------------------------------------------------
set(SCANDISKO_QT_MIN_VERSION 6.11)   # require at least this Qt 6 release
set(SCANDISKO_QT_MAX_VERSION 7.0)    # ...but stay within the Qt 6 series

# Floor: find_package fails if Qt is older than the minimum.
find_package(Qt6 ${SCANDISKO_QT_MIN_VERSION} REQUIRED COMPONENTS Core Widgets)

# Ceiling: reject the next major series (e.g. Qt 7) explicitly.
if(Qt6_VERSION VERSION_GREATER_EQUAL ${SCANDISKO_QT_MAX_VERSION})
    message(FATAL_ERROR
        "Scandisko requires Qt >= ${SCANDISKO_QT_MIN_VERSION} and < ${SCANDISKO_QT_MAX_VERSION}, "
        "but found Qt ${Qt6_VERSION}.\n"
        "Bump SCANDISKO_QT_MAX_VERSION in CMakeLists.txt to build against a newer major series.")
endif()

message(STATUS "Scandisko: Qt ${Qt6_VERSION} (required >= ${SCANDISKO_QT_MIN_VERSION}, < ${SCANDISKO_QT_MAX_VERSION})")

# The layer rules (which folder may include which), checked before any of
# the code compiles; scandisko_layer() below hooks every target to it.
include(StructureCheck)
# SCANDISKO_COVERAGE: the instrumented build's flags, set before any target.
include(Coverage)

# One static library per layer, lowest first; each links only the layers it
# may use (see tools/check_structure.py for the rules). src/app builds the
# executable.
add_subdirectory(src/core)
add_subdirectory(src/i18n)
add_subdirectory(src/audio)
add_subdirectory(src/platform)
add_subdirectory(src/scanner)
add_subdirectory(src/state)
add_subdirectory(src/ui)
add_subdirectory(src/app)

# format, format-check, tidy and cppcheck targets (pinned tools, see the module).
include(CodeQuality)

if(SCANDISKO_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# Everything in one target: cmake --build <dir> --target check.
include(Check)
