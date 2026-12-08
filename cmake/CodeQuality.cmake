# Formatter and linters, as build targets:
#
#   format        rewrite every source file in the .clang-format style
#   format-check  fail when a file isn't formatted
#   tidy          clang-tidy (.clang-tidy) on every source the build compiles
#   cppcheck      Cppcheck's whole-program unused-function check, app only
#
# The tools are pinned in tools/requirements.txt and found in the project's
# .venv first (python -m venv .venv, then pip install -r tools/requirements.txt).
# A missing tool or another version turns its targets into an error message.

set(SCANDISKO_REQUIREMENTS ${PROJECT_SOURCE_DIR}/tools/requirements.txt)
file(STRINGS ${SCANDISKO_REQUIREMENTS} _requirements)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${SCANDISKO_REQUIREMENTS})

# The version `name==<version>` pins, and the text its --version output must
# contain: `version <pin>`, or what the line's `# --version:` comment says
# (Cppcheck's wheel has its own version: `cppcheck==1.5.3   # --version: Cppcheck 2.22.0`).
function(_scandisko_pinned name out_pin out_expect)
    foreach(line IN LISTS _requirements)
        if(line MATCHES "^${name}==([^ #]+)")
            set(pin ${CMAKE_MATCH_1})
            set(expect "version ${pin}")
            if(line MATCHES "# *--version: *([^#]*[^# ])")
                set(expect "${CMAKE_MATCH_1}")
            endif()
        endif()
    endforeach()
    if(NOT pin)
        message(FATAL_ERROR "tools/requirements.txt pins no ${name}")
    endif()
    set(${out_pin} ${pin} PARENT_SCOPE)
    set(${out_expect} ${expect} PARENT_SCOPE)
endfunction()

# Sets <var> to the tool's path when the pinned version is there; otherwise
# leaves it empty and sets <var>_PROBLEM to what is wrong.
function(_scandisko_find_tool var name)
    _scandisko_pinned(${name} pin expect)
    find_program(${var} ${name}
        HINTS ${PROJECT_SOURCE_DIR}/.venv/Scripts ${PROJECT_SOURCE_DIR}/.venv/bin
        DOC "${name} ${pin} (tools/requirements.txt)")
    set(problem "")
    if(NOT ${var})
        set(problem "${name} not found")
    else()
        execute_process(COMMAND ${${var}} --version
            OUTPUT_VARIABLE version_out ERROR_VARIABLE version_out RESULT_VARIABLE result)
        # The version ends at a space or a line break: 2.22.0 is not 2.22.01.
        string(APPEND version_out " ")
        string(REPLACE "\n" " " version_out "${version_out}")
        string(FIND "${version_out}" "${expect} " found)
        if(NOT result EQUAL 0 OR found EQUAL -1)
            string(STRIP "${version_out}" version_out)
            set(problem "${${var}} is not the pinned ${name} ${pin}: ${version_out}")
        endif()
    endif()
    if(problem)
        message(STATUS "Scandisko: ${problem}; its targets will fail. "
                       "Run: python -m venv .venv && .venv/Scripts/pip install -r tools/requirements.txt "
                       "(.venv/bin/pip on macOS and Linux), then reconfigure.")
        set(${var} "" PARENT_SCOPE)
    else()
        message(STATUS "Scandisko: ${name} ${pin} at ${${var}}")
    endif()
    set(${var}_PROBLEM "${problem}" PARENT_SCOPE)
endfunction()

# A target that only explains why the real one can't run.
function(_scandisko_broken_target name problem)
    add_custom_target(${name}
        COMMAND ${CMAKE_COMMAND} -E echo "${name}: ${problem}. See tools/requirements.txt."
        COMMAND ${CMAKE_COMMAND} -E false
        VERBATIM)
endfunction()

find_package(Python3 3.9 COMPONENTS Interpreter)
_scandisko_find_tool(SCANDISKO_CLANG_FORMAT clang-format)
_scandisko_find_tool(SCANDISKO_CLANG_TIDY clang-tidy)
_scandisko_find_tool(SCANDISKO_CPPCHECK cppcheck)

file(GLOB_RECURSE SCANDISKO_FORMAT_FILES CONFIGURE_DEPENDS
    ${PROJECT_SOURCE_DIR}/src/*.cpp ${PROJECT_SOURCE_DIR}/src/*.h ${PROJECT_SOURCE_DIR}/src/*.mm
    ${PROJECT_SOURCE_DIR}/tests/*.cpp ${PROJECT_SOURCE_DIR}/tests/*.h)

if(SCANDISKO_CLANG_FORMAT)
    add_custom_target(format
        COMMAND ${SCANDISKO_CLANG_FORMAT} -i ${SCANDISKO_FORMAT_FILES}
        WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
        COMMENT "Formatting the sources"
        VERBATIM)
    add_custom_target(format-check
        COMMAND ${SCANDISKO_CLANG_FORMAT} --dry-run --Werror ${SCANDISKO_FORMAT_FILES}
        WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
        COMMENT "Checking the format (fix: --target format)"
        VERBATIM)
else()
    _scandisko_broken_target(format "${SCANDISKO_CLANG_FORMAT_PROBLEM}")
    _scandisko_broken_target(format-check "${SCANDISKO_CLANG_FORMAT_PROBLEM}")
endif()

if(NOT Python3_Interpreter_FOUND)
    _scandisko_broken_target(tidy "Python 3.9 or later not found")
elseif(SCANDISKO_CLANG_TIDY)
    # Every source the build compiles, from compile_commands.json; the build
    # runs first, so moc's output exists. The tests add themselves below.
    add_custom_target(tidy
        COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/tools/run_tidy.py
                --clang-tidy ${SCANDISKO_CLANG_TIDY}
                --build-dir ${CMAKE_BINARY_DIR}
                --source-dir ${PROJECT_SOURCE_DIR}
        WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
        COMMENT "clang-tidy"
        USES_TERMINAL
        VERBATIM)
    add_dependencies(tidy Scandisko)
else()
    _scandisko_broken_target(tidy "${SCANDISKO_CLANG_TIDY_PROBLEM}")
endif()

if(SCANDISKO_CPPCHECK)
    if(WIN32)
        set(_platform_library windows)
    else()
        set(_platform_library posix)
    endif()
    cmake_host_system_information(RESULT _cores QUERY NUMBER_OF_LOGICAL_CORES)
    # The app's own sources only: a function that only tests call is unused
    # in the app. Generated files (moc, resources) in the build tree are
    # skipped too.
    add_custom_target(cppcheck
        COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/cppcheck
        COMMAND ${SCANDISKO_CPPCHECK}
                --project=${CMAKE_BINARY_DIR}/compile_commands.json
                --enable=unusedFunction
                --library=qt --library=${_platform_library}
                --library=${PROJECT_SOURCE_DIR}/tools/cppcheck/scandisko.cfg
                -i ${CMAKE_BINARY_DIR} -i ${PROJECT_SOURCE_DIR}/tests
                --cppcheck-build-dir=${CMAKE_BINARY_DIR}/cppcheck -j ${_cores}
                --inline-suppr --error-exitcode=1 --quiet
                "--template={file}:{line}: {severity}: {message} [{id}]"
        WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
        COMMENT "Cppcheck: unused functions"
        USES_TERMINAL
        VERBATIM)
else()
    _scandisko_broken_target(cppcheck "${SCANDISKO_CPPCHECK_PROBLEM}")
endif()

# The tests' moc output must exist before clang-tidy reads their sources.
function(scandisko_quality_depends target)
    if(TARGET tidy)
        add_dependencies(tidy ${target})
    endif()
endfunction()
