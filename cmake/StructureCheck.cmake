# The structure check (tools/check_structure.py) as a build step: every
# Scandisko target depends on it, so a broken rule (a wrong-way include, an
# include cycle, a file over 500 lines, a color outside ui/style/, an unused
# translation or resource...) fails the build before anything compiles, with
# the file, line and rule. It runs again only when a file it reads changes.
# tests/CMakeLists.txt registers it with ctest too.
#
#   scandisko_layer(<target>)   the settings every Scandisko target shares

find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)

set(SCANDISKO_STRUCTURE_SCRIPT ${PROJECT_SOURCE_DIR}/tools/check_structure.py)
set(SCANDISKO_STRUCTURE_STAMP ${CMAKE_BINARY_DIR}/check-structure.stamp)
# Everything it reads: the sources, the tests, the resources and the CMake files.
file(GLOB_RECURSE SCANDISKO_STRUCTURE_INPUTS CONFIGURE_DEPENDS
    ${PROJECT_SOURCE_DIR}/src/* ${PROJECT_SOURCE_DIR}/tests/* ${PROJECT_SOURCE_DIR}/resources/*
    ${PROJECT_SOURCE_DIR}/cmake/*)

add_custom_command(
    OUTPUT ${SCANDISKO_STRUCTURE_STAMP}
    COMMAND ${Python3_EXECUTABLE} ${SCANDISKO_STRUCTURE_SCRIPT} --source-dir ${PROJECT_SOURCE_DIR}
    COMMAND ${CMAKE_COMMAND} -E touch ${SCANDISKO_STRUCTURE_STAMP}
    DEPENDS ${SCANDISKO_STRUCTURE_SCRIPT} ${SCANDISKO_STRUCTURE_INPUTS} ${PROJECT_SOURCE_DIR}/CMakeLists.txt
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
    COMMENT "Checking the structure rules"
    VERBATIM)
add_custom_target(check-structure DEPENDS ${SCANDISKO_STRUCTURE_STAMP})

# Strict compiler options, `src/` as the include root (includes are written as
# paths from there: "core/scan_tree.h"), and the structure check first.
function(scandisko_layer target)
    target_include_directories(${target} PUBLIC ${PROJECT_SOURCE_DIR}/src)
    scandisko_set_strict_options(${target})
    add_dependencies(${target} check-structure)
endfunction()
