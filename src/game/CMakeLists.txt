# Save files without the rest of the game: the launcher uses this too.
add_library(hgn_saves STATIC saves.cpp)
target_link_libraries(hgn_saves PUBLIC hgn_core)

add_library(hgn_game STATIC config_file.cpp timing.cpp state.cpp viewport.cpp camera.cpp cursor.cpp scene.cpp scenery.cpp zoom.cpp)
target_link_libraries(hgn_game PUBLIC hgn_saves hgn_runtime hgn_core PRIVATE hgn_platform hgn_play)
