# Strict compiler settings for every Scandisko target: warnings are errors, and
# Qt's hardening defines turn implicit or outdated API use into compile errors.
#
#   scandisko_set_strict_options(<target>)

set(SCANDISKO_CMAKE_DIR ${CMAKE_CURRENT_LIST_DIR})

function(scandisko_set_strict_options target)
    if(MSVC)
        # /W4: high warning level. /permissive-: standard conformance.
        # /utf-8: sources and literals are UTF-8 (the ru strings).
        # /Zc:__cplusplus: report the real language version (Qt checks it).
        target_compile_options(${target} PRIVATE /W4 /permissive- /WX /utf-8 /Zc:__cplusplus
            # A Qt header that trips C4702 in our build; see the header for why.
            "/FI${SCANDISKO_CMAKE_DIR}/msvc_qt_q20bit.h")
    else()
        target_compile_options(${target} PRIVATE
            -Wall -Wextra -Wpedantic -Wshadow -Wnon-virtual-dtor -Wold-style-cast
            -Wunused -Werror)
    endif()

    target_compile_definitions(${target} PRIVATE
        # Without it, qcompilerdetection.h switches off MSVC warnings such as
        # C4244 (lossy conversion) for every file that includes Qt.
        QT_CC_WARNINGS
        # No implicit const char* <-> QString: literals say their encoding.
        QT_NO_CAST_FROM_ASCII
        QT_NO_CAST_TO_ASCII
        # connect() rejects signal/slot pairs whose arguments narrow.
        QT_NO_NARROWING_CONVERSIONS_IN_CONNECT
        # operator+ on strings builds one result instead of temporaries.
        QT_USE_QSTRINGBUILDER)

    # Everything deprecated up to Qt 6.11 is gone. A static Qt can't take that:
    # the define makes some Qt functions inline in our code, while the static
    # libraries still define them (removed_api.cpp), and the link fails with
    # duplicate symbols. There, deprecation warnings (errors under /WX, -Werror)
    # give the same guarantee.
    get_target_property(qt_core_type Qt6::Core TYPE)
    if(qt_core_type STREQUAL "STATIC_LIBRARY")
        target_compile_definitions(${target} PRIVATE QT_WARN_DEPRECATED_UP_TO=0x060B00)
    else()
        target_compile_definitions(${target} PRIVATE QT_DISABLE_DEPRECATED_UP_TO=0x060B00)
    endif()
endfunction()
