add_library(hgn_logic STATIC bindings.cpp)
target_link_libraries(hgn_logic PUBLIC hgn_base hgn_port)
