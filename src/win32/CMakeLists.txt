add_library(hgn_win32 STATIC kernel32.cpp files.cpp locale.cpp user32.cpp gdi32.cpp pixels.cpp misc.cpp ddraw.cpp dsound.cpp winmm.cpp mixer.cpp winsock.cpp amstream.cpp)
target_link_libraries(hgn_win32 PUBLIC hgn_platform hgn_runtime hgn_audio hgn_core PRIVATE hgn_video)
