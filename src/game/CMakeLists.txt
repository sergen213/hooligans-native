# Save files without the guest runtime: the launcher uses this too.
add_library(hgn_saves STATIC saves.cpp)
target_link_libraries(hgn_saves PUBLIC hgn_core)

add_library(hgn_game STATIC config_file.cpp timing.cpp state.cpp viewport.cpp camera.cpp cursor.cpp scenery.cpp crash_guards.cpp)
target_link_libraries(hgn_game PUBLIC hgn_saves hgn_win32 hgn_runtime hgn_core PRIVATE hgn_platform hgn_play)
