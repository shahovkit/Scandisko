# The structure rules (tools/check_structure.py; every build runs them too),
# and whether the developer tools are in the executable exactly when
# SCANDISKO_DEV_TOOLS asks for them. Neither needs Qt Test, so the static
# build runs them as well.
add_test(NAME check_structure
    COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/tools/check_structure.py
            --source-dir ${PROJECT_SOURCE_DIR})
if(SCANDISKO_DEV_TOOLS)
    set(_dev_tools present)
else()
    set(_dev_tools absent)
endif()
add_test(NAME dev_tools_${_dev_tools}
    COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/tools/check_dev_tools.py
            $<TARGET_FILE:Scandisko> --expect ${_dev_tools})

# Characterization tests: they pin down today's behavior so the refactor can't
# change it silently. Qt Test is optional: the static Qt is built without
# testlib, and that build skips them.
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
    # QSKIP(message) is Qt's documented form, but the macro is variadic, and
    # Clang's -Wpedantic calls an empty `...` a C++20 extension.
    target_compile_options(${name} PRIVATE
        $<$<CXX_COMPILER_ID:Clang,AppleClang>:-Wno-variadic-macro-arguments-omitted>)
    scandisko_quality_depends(${name})
    add_test(NAME ${name} COMMAND ${name})
    set_property(GLOBAL APPEND PROPERTY SCANDISKO_TEST_TARGETS ${name})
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
scandisko_add_test(tst_sunburst_layout scandisko_ui)
scandisko_add_test(tst_strings scandisko_i18n)
scandisko_add_test(tst_scanner scandisko_scanner)
scandisko_add_test(tst_tree_finalizer scandisko_scanner)
scandisko_add_test(tst_app_state scandisko_state)
scandisko_add_test(tst_file_ops scandisko_platform)

# Line coverage per layer against its floor (cmake/Coverage.cmake,
# tools/check_coverage.py), once the app and every test are built.
get_property(_tests GLOBAL PROPERTY SCANDISKO_TEST_TARGETS)
scandisko_add_coverage_target(Scandisko ${_tests})
