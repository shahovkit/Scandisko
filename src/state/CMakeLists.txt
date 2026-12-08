# state: AppState, the one place that drives scans and holds the results and
# the navigation the UI shows.
add_library(scandisko_state STATIC
    app_state.cpp app_state.h
)
scandisko_layer(scandisko_state)
target_link_libraries(scandisko_state
    PUBLIC scandisko_core Qt6::Widgets
    PRIVATE scandisko_scanner scandisko_platform scandisko_i18n)
