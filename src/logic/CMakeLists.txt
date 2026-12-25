add_library(hgn_logic STATIC bindings.cpp brain.cpp buildings.cpp classes.cpp combat.cpp create.cpp events.cpp info.cpp leader.cpp map.cpp movement.cpp moves.cpp object_bindings.cpp objects.cpp orders.cpp planning.cpp plans.cpp player.cpp record.cpp record_bindings.cpp simulation.cpp spawn.cpp things.cpp unit_bindings.cpp unit_state.cpp units.cpp vehicles.cpp way_bindings.cpp ways.cpp weapons.cpp world.cpp)
target_link_libraries(hgn_logic PUBLIC hgn_base hgn_port)
# The objects have the layout of the original and inherit members, which offsetof handles in GCC and Clang.
target_compile_options(hgn_logic PUBLIC $<$<COMPILE_LANGUAGE:CXX>:-Wno-invalid-offsetof>)
