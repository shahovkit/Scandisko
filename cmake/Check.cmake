# One entry point for every check:
#
#   cmake --build <dir> --target check
#
# builds the app and the tests, then runs format-check, the structure rules,
# clang-tidy, Cppcheck, the tests (ctest) and the coverage floors. Any failure
# fails the target. The steps are targets of their own too.
#
# A build without Qt Test (the static Qt) has no tests to measure, so its
# check has no coverage step; ctest still runs the structure and dev-tools
# checks there.

get_property(_check_tests GLOBAL PROPERTY SCANDISKO_TEST_TARGETS)
set(_check_steps format-check check-structure tidy cppcheck)
if(TARGET coverage)
    list(APPEND _check_steps coverage)
else()
    message(STATUS "Scandisko: no Qt Test, so check runs without the coverage floors")
endif()

if(NOT SCANDISKO_BUILD_TESTS)
    message(STATUS "Scandisko: SCANDISKO_BUILD_TESTS is OFF, so check runs no tests")
    add_custom_target(check)
elseif(SCANDISKO_COVERAGE)
    # The coverage step runs every test already, under the collector.
    add_custom_target(check)
else()
    add_custom_target(check
        COMMAND ${CMAKE_CTEST_COMMAND} --test-dir ${CMAKE_BINARY_DIR} -C $<CONFIG> --output-on-failure
        COMMENT "Running the tests"
        USES_TERMINAL
        VERBATIM)
endif()
add_dependencies(check Scandisko ${_check_tests} ${_check_steps})
