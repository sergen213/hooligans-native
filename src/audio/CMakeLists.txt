add_library(hgn_audio STATIC mixer.cpp)
target_link_libraries(hgn_audio PUBLIC hgn_core SDL3::SDL3)
