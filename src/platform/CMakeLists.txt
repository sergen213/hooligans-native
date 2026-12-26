add_library(hgn_platform STATIC alpha.cpp archive.cpp cd_audio.cpp clock.cpp drive.cpp events.cpp exports.cpp files.cpp film.cpp graphic.cpp host.cpp input.cpp names.cpp picture_file.cpp pixels.cpp pointer.cpp program.cpp report.cpp
    screen.cpp settings.cpp sound.cpp text.cpp)
target_link_libraries(hgn_platform PUBLIC hgn_port hgn_core PRIVATE hgn_audio hgn_video)
