# core: the scan tree and the plain data and helpers built on it. QtCore only:
# no QtGui or QtWidgets, so no colors and no widgets.
add_library(scandisko_core STATIC
    app_types.h
    file_types.cpp file_types.h
    scan_progress.h
    scan_tree.cpp scan_tree.h
)
scandisko_layer(scandisko_core)
target_link_libraries(scandisko_core PUBLIC Qt6::Core)
