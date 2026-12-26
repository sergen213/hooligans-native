add_library(hgn_runtime STATIC memory.cpp modules.cpp sync.cpp thread.cpp)
target_link_libraries(hgn_runtime PUBLIC hgn_core)
