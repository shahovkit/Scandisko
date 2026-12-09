# ui: the pages, the chart, the controls they share and the style (all colors).
# It drives scans only through state, never the scanner itself.
add_library(scandisko_ui STATIC
    layout_metrics.h
    chart/disco_ball.h
    chart/disco_ball_mirrors.cpp chart/disco_ball_mirrors.h
    chart/legend_widget.cpp chart/legend_widget.h
    chart/ray_painting.cpp chart/ray_painting.h
    chart/ray_scheduler.cpp chart/ray_scheduler.h
    chart/ring_geometry.cpp chart/ring_geometry.h
    chart/scan_dial.cpp chart/scan_dial.h
    chart/sunburst_layout.cpp chart/sunburst_layout.h
    chart/sunburst_painting.cpp chart/sunburst_painting.h
    chart/sunburst_widget.cpp chart/sunburst_widget.h
    controls/bar_frame.cpp controls/bar_frame.h
    controls/breadcrumb_bar.cpp controls/breadcrumb_bar.h
    controls/drive_card.cpp controls/drive_card.h
    controls/folder_button.cpp controls/folder_button.h
    controls/icon_button.cpp controls/icon_button.h
    controls/item_menu.cpp controls/item_menu.h
    controls/logo_mark.cpp controls/logo_mark.h
    controls/progress_line.cpp controls/progress_line.h
    controls/pulse_dot.cpp controls/pulse_dot.h
    controls/status_line.cpp controls/status_line.h
    dialogs/licenses_dialog.cpp dialogs/licenses_dialog.h
    dialogs/settings_dialog.cpp dialogs/settings_dialog.h
    pages/drives_page.cpp pages/drives_page.h
    pages/results_page.cpp pages/results_page.h
    pages/scan_page.cpp pages/scan_page.h
    style/icons.cpp style/icons.h
    style/palette.cpp style/palette.h
    style/theme.cpp style/theme.h
)
scandisko_layer(scandisko_ui)
target_link_libraries(scandisko_ui
    PUBLIC scandisko_state scandisko_core scandisko_platform scandisko_i18n Qt6::Widgets)

if(WIN32)
    # The window buttons that replace the removed title bar.
    target_sources(scandisko_ui PRIVATE controls/caption_buttons.cpp controls/caption_buttons.h)
endif()
