# platform: what differs per operating system, behind one interface: drives
# and system info, file operations, the window chrome and the frame timer.
add_library(scandisko_platform STATIC
    file_ops.cpp file_ops.h
    frame_timer.cpp frame_timer.h
    system_info.cpp system_info.h
)
scandisko_layer(scandisko_platform)
target_link_libraries(scandisko_platform PUBLIC Qt6::Widgets PRIVATE scandisko_i18n)

if(WIN32)
    # Title bar removal for the window buttons that replace it.
    target_sources(scandisko_platform PRIVATE win_window.cpp win_window.h)
    # dwmapi: dark title bar; shell32/advapi32: restart as administrator;
    # ole32/uuid: Explorer's delete (IFileOperation).
    target_link_libraries(scandisko_platform PRIVATE dwmapi shell32 advapi32 ole32 uuid)
elseif(APPLE)
    # Title bar integration (Objective-C++, AppKit).
    target_sources(scandisko_platform PRIVATE mac_window.mm mac_window.h)
    target_link_libraries(scandisko_platform PRIVATE "-framework AppKit")
endif()
