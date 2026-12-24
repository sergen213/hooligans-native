add_library(hgn_base STATIC array.cpp memory.cpp bindings.cpp)
target_link_libraries(hgn_base PUBLIC hgn_port)
