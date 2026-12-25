add_library(hgn_play STATIC appearance.cpp bindings.cpp effects.cpp layers.cpp loading.cpp mission.cpp resources.cpp sounds.cpp space.cpp things.cpp tiles.cpp)
target_link_libraries(hgn_play PUBLIC hgn_ui hgn_base hgn_logic hgn_port)
