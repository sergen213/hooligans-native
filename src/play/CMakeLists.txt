add_library(hgn_play STATIC appearance.cpp bindings.cpp cheats.cpp effects.cpp game.cpp info.cpp layers.cpp listener.cpp loading.cpp message_window.cpp mission.cpp panels.cpp popup.cpp resources.cpp running.cpp shop_fronts.cpp shade.cpp shadows.cpp shops.cpp sounds.cpp space.cpp things.cpp tiles.cpp)
target_link_libraries(hgn_play PUBLIC hgn_ui hgn_base hgn_logic hgn_triggers hgn_match hgn_port)
