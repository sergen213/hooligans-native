find_package(PkgConfig REQUIRED)
pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET libavformat libavcodec libavutil)
add_library(hgn_video STATIC movie.cpp)
target_link_libraries(hgn_video PUBLIC hgn_core PRIVATE PkgConfig::FFMPEG)
