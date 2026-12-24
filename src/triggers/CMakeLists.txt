add_library(hgn_triggers STATIC bindings.cpp)
target_link_libraries(hgn_triggers PUBLIC hgn_logic hgn_base hgn_port)
