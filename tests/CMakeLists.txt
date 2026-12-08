# Characterization tests: they pin down today's behavior so the refactor can't
# change it silently. Qt Test is optional: the static Qt is built without
# testlib, and that build skips the tests.
find_package(Qt6 ${SCANDISKO_QT_MIN_VERSION} QUIET COMPONENTS Test)
if(NOT Qt6Test_FOUND)
    message(STATUS "Scandisko: Qt6::Test not found, tests are not built")
    return()
endif()

# scandisko_add_test(<name> <layer library>...): tests/<name>.cpp, linked to
# the layers it tests.
function(scandisko_add_test name)
    add_executable(${name} ${name}.cpp test_util.h)
    target_link_libraries(${name} PRIVATE ${ARGN} Qt6::Test)
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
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

scandisko_add_test(tst_scan_tree scandisko_core)
scandisko_add_test(tst_file_types scandisko_core)
scandisko_add_test(tst_palette scandisko_ui)
scandisko_add_test(tst_strings scandisko_i18n)
scandisko_add_test(tst_scanner scandisko_scanner)
scandisko_add_test(tst_app_state scandisko_state)
scandisko_add_test(tst_file_ops scandisko_platform)
