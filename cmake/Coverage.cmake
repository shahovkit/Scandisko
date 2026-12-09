# Line coverage, checked against a floor per layer (tools/check_coverage.py).
#
#   -DSCANDISKO_COVERAGE=ON   an instrumented build: unoptimized, with debug
#                             info (MSVC: /Zi /Od /Ob0, linker /PROFILE; GCC
#                             and Clang: -O0 -g --coverage), RelWithDebInfo.
#   coverage                  the target. In a coverage build it runs the tests
#                             under the collector, writes <build>/coverage.xml
#                             (Cobertura) and checks the floors. In any other
#                             build it configures a coverage build in
#                             <build>/coverage and runs the target there.
#
# The collector is Microsoft.CodeCoverage.Console (it ships with Visual Studio
# and its Build Tools) for MSVC, and gcovr (pinned in tools/requirements.txt)
# for GCC and Clang.
#
# This file sets the compiler flags, so the root CMakeLists.txt includes it
# before any target; tests/CMakeLists.txt calls scandisko_add_coverage_target()
# once the tests exist.

option(SCANDISKO_COVERAGE "Instrument the build for line coverage (the coverage target)" OFF)

if(SCANDISKO_COVERAGE)
    get_property(_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
    if(NOT _multi_config)
        if(NOT CMAKE_BUILD_TYPE)
            set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
        elseif(NOT CMAKE_BUILD_TYPE STREQUAL "RelWithDebInfo")
            message(FATAL_ERROR "SCANDISKO_COVERAGE needs CMAKE_BUILD_TYPE=RelWithDebInfo "
                                "(its flags are the instrumented ones), not ${CMAKE_BUILD_TYPE}.")
        endif()
    endif()
    if(MSVC)
        # No optimization and no inlining, so every source line keeps its code.
        set(CMAKE_CXX_FLAGS_RELWITHDEBINFO "/Zi /Od /Ob0 /DNDEBUG")
        # /PROFILE lets the collector instrument the binaries; it rules out
        # incremental linking.
        set(CMAKE_EXE_LINKER_FLAGS_RELWITHDEBINFO "/debug /INCREMENTAL:NO")
        add_link_options(/PROFILE)
    else()
        set(CMAKE_CXX_FLAGS_RELWITHDEBINFO "-O0 -g -DNDEBUG")
        set(CMAKE_OBJCXX_FLAGS_RELWITHDEBINFO "-O0 -g -DNDEBUG")
        add_compile_options(--coverage)
        add_link_options(--coverage)
    endif()
endif()

set(SCANDISKO_COVERAGE_REPORT ${CMAKE_BINARY_DIR}/coverage.xml)
set(_check_coverage
    ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/tools/check_coverage.py
    --report ${SCANDISKO_COVERAGE_REPORT}
    --source-dir ${PROJECT_SOURCE_DIR}
    --build-dir ${CMAKE_BINARY_DIR}
    --badge ${CMAKE_BINARY_DIR}/coverage-badge.json)
set(_ctest ${CMAKE_CTEST_COMMAND} --test-dir ${CMAKE_BINARY_DIR} -C $<CONFIG> --output-on-failure)

# The real target, in a coverage build.
function(_scandisko_measure_coverage)
    if(MSVC)
        # Next to the compiler: <VS>/VC/Tools/MSVC/<version>/bin/Host<arch>/<arch>/cl.exe.
        get_filename_component(compiler_dir ${CMAKE_CXX_COMPILER} DIRECTORY)
        get_filename_component(vs_dir "${compiler_dir}/../../../../../../.." ABSOLUTE)
        find_program(SCANDISKO_COVERAGE_CONSOLE Microsoft.CodeCoverage.Console
            HINTS "$ENV{VSINSTALLDIR}/Common7/IDE/Extensions/Microsoft/CodeCoverage.Console"
                  "${vs_dir}/Common7/IDE/Extensions/Microsoft/CodeCoverage.Console"
            DOC "Microsoft's code coverage collector (Visual Studio / Build Tools)")
        if(NOT SCANDISKO_COVERAGE_CONSOLE)
            _scandisko_broken_target(coverage
                "Microsoft.CodeCoverage.Console not found (it ships with Visual Studio 2022 and its Build Tools)")
            return()
        endif()
        # The collector instruments ctest's child processes, the test
        # executables. It exits 0 whatever ctest returns, so the failed tests
        # come from ctest's JUnit report instead.
        set(results ${CMAKE_BINARY_DIR}/coverage-tests.xml)
        add_custom_target(coverage
            COMMAND ${CMAKE_COMMAND} -E rm -f ${SCANDISKO_COVERAGE_REPORT} ${results}
            COMMAND ${SCANDISKO_COVERAGE_CONSOLE} collect --nologo
                    --output ${SCANDISKO_COVERAGE_REPORT} --output-format cobertura
                    ${_ctest} --output-junit ${results}
            COMMAND ${_check_coverage} --test-results ${results}
            WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
            COMMENT "Coverage: running the tests under the collector"
            USES_TERMINAL
            VERBATIM)
    else()
        _scandisko_find_tool(SCANDISKO_GCOVR gcovr)
        if(NOT SCANDISKO_GCOVR)
            _scandisko_broken_target(coverage "${SCANDISKO_GCOVR_PROBLEM}")
            return()
        endif()
        # --delete removes the counters it read, so the next run starts at zero.
        add_custom_target(coverage
            COMMAND ${_ctest}
            COMMAND ${SCANDISKO_GCOVR} --root ${PROJECT_SOURCE_DIR}
                    --filter ${PROJECT_SOURCE_DIR}/src/ --delete
                    --cobertura ${SCANDISKO_COVERAGE_REPORT}
                    ${CMAKE_BINARY_DIR}
            COMMAND ${_check_coverage}
            WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
            COMMENT "Coverage: running the tests, collecting with gcovr"
            USES_TERMINAL
            VERBATIM)
    endif()
endfunction()

# Any other build: the same project, configured for coverage next to it.
function(_scandisko_nested_coverage)
    set(dir ${CMAKE_BINARY_DIR}/coverage)
    set(configure ${CMAKE_COMMAND} -S ${PROJECT_SOURCE_DIR} -B ${dir} -G ${CMAKE_GENERATOR}
        -DCMAKE_BUILD_TYPE=RelWithDebInfo -DSCANDISKO_COVERAGE=ON
        "-DCMAKE_PREFIX_PATH=${CMAKE_PREFIX_PATH}" -DQt6_DIR=${Qt6_DIR}
        -DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER})
    if(CMAKE_MAKE_PROGRAM)
        list(APPEND configure -DCMAKE_MAKE_PROGRAM=${CMAKE_MAKE_PROGRAM})
    endif()
    if(CMAKE_GENERATOR_PLATFORM)
        list(APPEND configure -A ${CMAKE_GENERATOR_PLATFORM})
    endif()
    add_custom_target(coverage
        COMMAND ${configure}
        COMMAND ${CMAKE_COMMAND} --build ${dir} --config RelWithDebInfo --target coverage
        COMMENT "Coverage: an instrumented build in ${dir}"
        USES_TERMINAL
        VERBATIM)
endfunction()

# scandisko_add_coverage_target(<target>...): the coverage target, which runs
# after the given targets (the app and the tests) are built.
function(scandisko_add_coverage_target)
    if(SCANDISKO_COVERAGE)
        _scandisko_measure_coverage()
        if(TARGET coverage AND ARGN)
            add_dependencies(coverage ${ARGN})
        endif()
    else()
        _scandisko_nested_coverage()
    endif()
endfunction()
