add_library(hgn_port STATIC port.cpp journal.cpp leftover.cpp)
target_link_libraries(hgn_port PUBLIC hgn_runtime hgn_core)
