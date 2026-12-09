# app: the executable — main() and the main window that holds the pages.
set(SCANDISKO_RESOURCES ${PROJECT_SOURCE_DIR}/resources)

add_executable(Scandisko MACOSX_BUNDLE
    main.cpp
    main_window.cpp main_window.h
)
scandisko_layer(Scandisko)
# At the top of the build folder (build/Scandisko.exe), as before the layers.
set_target_properties(Scandisko PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
target_link_libraries(Scandisko PRIVATE
    scandisko_ui scandisko_state scandisko_platform scandisko_i18n scandisko_core Qt6::Widgets)

target_compile_definitions(Scandisko PRIVATE SCANDISKO_VERSION="${PROJECT_VERSION}")

# Qt resource file: the window icons, and the licenses (shown in Settings).
qt_add_resources(SCANDISKO_QRC_SOURCES ${SCANDISKO_RESOURCES}/resources.qrc)
target_sources(Scandisko PRIVATE ${SCANDISKO_QRC_SOURCES})

if(WIN32)
    set_target_properties(Scandisko PROPERTIES WIN32_EXECUTABLE TRUE)
    # Windows application icon (embedded in the .exe via .rc resource file).
    # Resource compilers do not reliably track files referenced by .rc files.
    set_source_files_properties(${SCANDISKO_RESOURCES}/app.rc PROPERTIES
        OBJECT_DEPENDS ${SCANDISKO_RESOURCES}/disco.ico)
    target_sources(Scandisko PRIVATE ${SCANDISKO_RESOURCES}/app.rc)
endif()

if(APPLE)
    # A proper .app bundle rather than a bare Unix executable.
    set(MACOSX_ICON_SOURCE ${SCANDISKO_RESOURCES}/Disco.icns)
    get_filename_component(MACOSX_ICON_NAME ${MACOSX_ICON_SOURCE} NAME)
    set_source_files_properties(${MACOSX_ICON_SOURCE} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    target_sources(Scandisko PRIVATE ${MACOSX_ICON_SOURCE})
    set_target_properties(Scandisko PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_BUNDLE_NAME "Scandisko"
        MACOSX_BUNDLE_GUI_IDENTIFIER "io.github.shahovkit.scandisko"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
        MACOSX_BUNDLE_COPYRIGHT "© 2026 Shakhov Nikita"
        MACOSX_BUNDLE_ICON_FILE ${MACOSX_ICON_NAME}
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

if(UNIX AND NOT APPLE)
    # `cmake --install` lays out the usual Linux tree: the executable, its menu
    # entry and its icon. The release workflow installs into an AppDir and
    # packs that into an AppImage.
    include(GNUInstallDirs)
    install(TARGETS Scandisko RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    install(FILES ${SCANDISKO_RESOURCES}/linux/scandisko.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES ${SCANDISKO_RESOURCES}/linux/scandisko.png
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps)
    # The license texts (NOTICE.md: the reserved name and logo, Qt's notice).
    install(FILES ${PROJECT_SOURCE_DIR}/LICENSE ${PROJECT_SOURCE_DIR}/NOTICE.md
        ${PROJECT_SOURCE_DIR}/LICENSES/LGPL-3.0-only.txt
        DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/scandisko)
endif()
