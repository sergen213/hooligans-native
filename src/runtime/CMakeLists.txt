add_library(hgn_runtime STATIC switch.S seh32.S seh.cpp thread.cpp memory.cpp loader.cpp hook.cpp sync.cpp)
target_link_libraries(hgn_runtime PUBLIC hgn_core)
# Guest transitions switch stacks, which a CET shadow stack would reject.
target_compile_options(hgn_runtime PRIVATE -fcf-protection=none)
