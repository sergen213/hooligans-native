add_library(hgn_ui STATIC bindings.cpp)
target_link_libraries(hgn_ui PUBLIC hgn_base hgn_port)
