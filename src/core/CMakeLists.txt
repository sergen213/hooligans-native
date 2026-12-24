add_library(hgn_core STATIC log.cpp paths.cpp config.cpp atomic_file.cpp)
target_link_libraries(hgn_core PUBLIC Threads::Threads)
