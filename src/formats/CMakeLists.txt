find_package(ZLIB REQUIRED)
add_library(hgn_formats STATIC png.cpp)
target_link_libraries(hgn_formats PUBLIC hgn_core PRIVATE ZLIB::ZLIB)
