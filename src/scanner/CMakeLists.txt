# scanner: the scan engine and the filesystem backend of this platform.
add_library(scandisko_scanner STATIC
    listing_pool.cpp listing_pool.h
    scan_backend.h
    scan_engine.cpp scan_engine.h
    tree_finalizer.cpp tree_finalizer.h
)
scandisko_layer(scandisko_scanner)
target_link_libraries(scandisko_scanner PUBLIC scandisko_core Qt6::Core)

# The platform's filesystem enumeration backend.
if(WIN32)
    target_sources(scandisko_scanner PRIVATE scan_backend_win.cpp)
elseif(APPLE)
    target_sources(scandisko_scanner PRIVATE scan_backend_mac.cpp)
else()
    target_sources(scandisko_scanner PRIVATE scan_backend_generic.cpp)
endif()
