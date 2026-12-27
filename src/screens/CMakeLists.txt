add_library(hgn_screens STATIC bindings.cpp level.cpp lists.cpp matches.cpp menu.cpp missions.cpp pages.cpp plate_button.cpp quick_save.cpp players.cpp scroll.cpp setup.cpp sounds.cpp splash.cpp
    statistics.cpp tutorial.cpp)
target_link_libraries(hgn_screens PUBLIC hgn_match hgn_ui hgn_base hgn_port PRIVATE hgn_saves hgn_platform)
