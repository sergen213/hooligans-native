add_library(hgn_logic STATIC bindings.cpp brain.cpp classes.cpp combat.cpp events.cpp info.cpp leader.cpp map.cpp movement.cpp moves.cpp orders.cpp planning.cpp plans.cpp player.cpp record_bindings.cpp things.cpp unit_bindings.cpp unit_state.cpp units.cpp way_bindings.cpp ways.cpp weapons.cpp world.cpp)
target_link_libraries(hgn_logic PUBLIC hgn_base hgn_port)
# The objects have the layout of the original and inherit members, which offsetof handles in GCC and Clang.
target_compile_options(hgn_logic PUBLIC $<$<COMPILE_LANGUAGE:CXX>:-Wno-invalid-offsetof>)
