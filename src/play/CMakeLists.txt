add_library(hgn_play STATIC appearance.cpp bindings.cpp effects.cpp game.cpp layers.cpp listener.cpp loading.cpp mission.cpp panels.cpp popup.cpp resources.cpp running.cpp shop_fronts.cpp sounds.cpp space.cpp things.cpp tiles.cpp)
target_link_libraries(hgn_play PUBLIC hgn_ui hgn_base hgn_logic hgn_match hgn_port)
