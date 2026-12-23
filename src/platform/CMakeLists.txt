add_library(ec_platform STATIC
    platform.h
    null/nullplatform.h null/nullplatform.cpp
    createplatform.cpp
)
target_link_libraries(ec_platform PUBLIC ec_core Qt6::Core Qt6::Gui PRIVATE ec_options)

if(UNIX AND NOT APPLE)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(EC_XCB REQUIRED IMPORTED_TARGET xcb xcb-xtest xcb-keysyms xkbcommon)
    target_sources(ec_platform PRIVATE x11/x11platform.h x11/x11platform.cpp)
    target_link_libraries(ec_platform PRIVATE PkgConfig::EC_XCB)
    target_compile_definitions(ec_platform PRIVATE EC_HAVE_X11)
endif()
