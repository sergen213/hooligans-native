add_library(hgn_net STATIC bindings.cpp)
target_link_libraries(hgn_net PUBLIC hgn_base hgn_port)
