cmake_minimum_required(VERSION 3.16)
project(Scandisko LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# ---------------------------------------------------------------------------
# Build requirements — enforced at configure time.
# Edit the version floors/ceilings here; CMake aborts with a clear message
# if a dependency falls outside the supported range.
# ---------------------------------------------------------------------------
set(SCANDISKO_QT_MIN_VERSION 6.11)   # require at least this Qt 6 release
set(SCANDISKO_QT_MAX_VERSION 7.0)    # ...but stay within the Qt 6 series

# Floor: find_package fails if Qt is older than the minimum.
find_package(Qt6 ${SCANDISKO_QT_MIN_VERSION} REQUIRED COMPONENTS Widgets)

# Ceiling: reject the next major series (e.g. Qt 7) explicitly.
if(Qt6_VERSION VERSION_GREATER_EQUAL ${SCANDISKO_QT_MAX_VERSION})
    message(FATAL_ERROR
        "Scandisko requires Qt >= ${SCANDISKO_QT_MIN_VERSION} and < ${SCANDISKO_QT_MAX_VERSION}, "
        "but found Qt ${Qt6_VERSION}.\n"
        "Bump SCANDISKO_QT_MAX_VERSION in CMakeLists.txt to build against a newer major series.")
endif()

message(STATUS "Scandisko: Qt ${Qt6_VERSION} (required >= ${SCANDISKO_QT_MIN_VERSION}, < ${SCANDISKO_QT_MAX_VERSION})")

# Select the platform-specific filesystem enumeration backend.
if(WIN32)
    set(SCAN_BACKEND_SOURCE src/scanner/scan_backend_win.cpp)
elseif(APPLE)
    set(SCAN_BACKEND_SOURCE src/scanner/scan_backend_mac.cpp)
else()
    set(SCAN_BACKEND_SOURCE src/scanner/scan_backend_generic.cpp)
endif()

set(SOURCES
    src/main.cpp
    src/i18n/strings.cpp
    src/charts/chart_colors.cpp
    src/charts/sunburst_widget.cpp
    src/models/scan_tree.cpp
    src/scanner/scan_engine.cpp
    src/state/app_state.cpp
    ${SCAN_BACKEND_SOURCE}
    src/platform/system_info.cpp
    src/platform/file_ops.cpp
    src/widgets/theme.cpp
    src/widgets/icons.cpp
    src/widgets/main_window.cpp
    src/widgets/drives_page.cpp
    src/widgets/scan_page.cpp
    src/widgets/results_page.cpp
    src/widgets/item_menu.cpp
    src/widgets/settings_dialog.cpp
)

set(HEADERS
    src/models/app_types.h
    src/models/scan_tree.h
    src/models/scan_progress.h
    src/i18n/strings.h
    src/charts/chart_colors.h
    src/charts/sunburst_widget.h
    src/scanner/scan_engine.h
    src/scanner/scan_backend.h
    src/state/app_state.h
    src/platform/system_info.h
    src/platform/file_ops.h
    src/widgets/theme.h
    src/widgets/icons.h
    src/widgets/main_window.h
    src/widgets/drives_page.h
    src/widgets/scan_page.h
    src/widgets/results_page.h
    src/widgets/item_menu.h
    src/widgets/settings_dialog.h
)

# On macOS, build a proper .app bundle rather than a bare Unix executable.
set(MACOSX_ICON_SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/resources/AppIcon.icns)
if(APPLE AND EXISTS ${MACOSX_ICON_SOURCE})
    set(MACOSX_ICON_FILE AppIcon.icns)
    set_source_files_properties(${MACOSX_ICON_SOURCE} PROPERTIES
        MACOSX_PACKAGE_LOCATION Resources)
    list(APPEND SOURCES ${MACOSX_ICON_SOURCE})
endif()

# Windows application icon (embedded in the .exe via .rc resource file).
if(WIN32)
    set(WIN_ICON_RC ${CMAKE_CURRENT_SOURCE_DIR}/resources/app.rc)
endif()

# Qt resource file (embeds icon.png for use as window icon at runtime).
qt_add_resources(QRC_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/resources/resources.qrc)

add_executable(Scandisko MACOSX_BUNDLE ${SOURCES} ${HEADERS} ${QRC_SOURCES} ${WIN_ICON_RC})

target_include_directories(Scandisko PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_link_libraries(Scandisko PRIVATE Qt6::Widgets)

if(APPLE)
    # Title bar integration (Objective-C++, AppKit).
    enable_language(OBJCXX)
    target_sources(Scandisko PRIVATE src/platform/mac_window.mm src/platform/mac_window.h)
    target_link_libraries(Scandisko PRIVATE "-framework AppKit")
endif()

if(WIN32)
    set_target_properties(Scandisko PROPERTIES WIN32_EXECUTABLE TRUE)
    # dwmapi: dark title bar; shell32/advapi32: restart as administrator;
    # ole32/uuid: Explorer's delete (IFileOperation).
    target_link_libraries(Scandisko PRIVATE dwmapi shell32 advapi32 ole32 uuid)
endif()

if(APPLE)
    set_target_properties(Scandisko PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_BUNDLE_NAME "Scandisko"
        MACOSX_BUNDLE_GUI_IDENTIFIER "io.github.shahovkit.scandisko"
        MACOSX_BUNDLE_BUNDLE_VERSION "1.0.0"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "1.0.0"
        MACOSX_BUNDLE_COPYRIGHT "© 2026 shahovkit"
        MACOSX_BUNDLE_ICON_FILE "${MACOSX_ICON_FILE}"
    )

    # Bundle the Qt frameworks inside the .app so it runs on Macs without
    # Homebrew Qt installed. Run `cmake --build . --target deploy` after build.
    find_program(MACDEPLOYQT_EXECUTABLE macdeployqt
        HINTS "${Qt6_DIR}/../../../bin" /opt/homebrew/bin)
    if(MACDEPLOYQT_EXECUTABLE)
        add_custom_target(deploy
            COMMAND "${MACDEPLOYQT_EXECUTABLE}"
                    "$<TARGET_BUNDLE_DIR:Scandisko>"
                    -always-overwrite
            # macdeployqt signs sub-libraries mid-copy, leaving the bundle's
            # signature inconsistent. Strip extended attributes (they corrupt
            # the signature seal) and re-sign the whole tree ad-hoc in one pass
            # so macOS launches it without a "damaged app" warning.
            COMMAND xattr -cr "$<TARGET_BUNDLE_DIR:Scandisko>"
            COMMAND codesign --force --deep --sign - "$<TARGET_BUNDLE_DIR:Scandisko>"
            DEPENDS Scandisko
            COMMENT "Bundling Qt frameworks into Scandisko.app via macdeployqt"
            VERBATIM)
    endif()
endif()
