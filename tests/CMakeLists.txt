# Characterization tests: they pin down today's behavior so the refactor can't
# change it silently. Qt Test is optional: the static Qt is built without
# testlib, and that build skips the tests.
find_package(Qt6 ${SCANDISKO_QT_MIN_VERSION} QUIET COMPONENTS Test)
if(NOT Qt6Test_FOUND)
    message(STATUS "Scandisko: Qt6::Test not found, tests are not built")
    return()
endif()

set(SCANDISKO_SRC ${PROJECT_SOURCE_DIR}/src)

# The non-UI sources the tests exercise, compiled once for every test.
add_library(scandisko_testlib STATIC
    ${SCANDISKO_SRC}/models/scan_tree.cpp
    ${SCANDISKO_SRC}/charts/chart_colors.cpp
    ${SCANDISKO_SRC}/i18n/strings.cpp
    ${SCANDISKO_SRC}/scanner/scan_engine.cpp
    ${SCANDISKO_SRC}/scanner/scan_engine.h
    ${PROJECT_SOURCE_DIR}/${SCAN_BACKEND_SOURCE}
    ${SCANDISKO_SRC}/state/app_state.cpp
    ${SCANDISKO_SRC}/state/app_state.h
    ${SCANDISKO_SRC}/platform/system_info.cpp
    ${SCANDISKO_SRC}/platform/file_ops.cpp
)
target_include_directories(scandisko_testlib PUBLIC ${SCANDISKO_SRC} ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(scandisko_testlib PUBLIC Qt6::Widgets Qt6::Test)
scandisko_set_strict_options(scandisko_testlib)
if(WIN32)
    target_link_libraries(scandisko_testlib PUBLIC dwmapi shell32 advapi32 ole32 uuid)
endif()

function(scandisko_add_test name)
    add_executable(${name} ${name}.cpp test_util.h)
    target_link_libraries(${name} PRIVATE scandisko_testlib)
    scandisko_set_strict_options(${name})
    scandisko_quality_depends(${name})
    add_test(NAME ${name} COMMAND ${name})
    # A system dialog (e.g. from a delete) would wait forever; fail instead.
    set_tests_properties(${name} PROPERTIES TIMEOUT 120)
    if(WIN32)
        # Find the Qt DLLs without windeployqt.
        set_tests_properties(${name} PROPERTIES
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${QT6_INSTALL_PREFIX}/${QT6_INSTALL_BINS}")
    endif()
endfunction()

scandisko_add_test(tst_scan_tree)
scandisko_add_test(tst_chart_colors)
scandisko_add_test(tst_strings)
scandisko_add_test(tst_scanner)
scandisko_add_test(tst_app_state)
scandisko_add_test(tst_file_ops)
