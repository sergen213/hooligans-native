add_library(hgn_port STATIC port.cpp)
target_link_libraries(hgn_port PUBLIC hgn_image hgn_runtime hgn_core)
