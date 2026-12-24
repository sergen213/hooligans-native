add_library(hgn_triggers STATIC actions.cpp arrivals.cpp bindings.cpp conditions.cpp custom_trigger.cpp editor.cpp plan.cpp plan_items.cpp property_list.cpp score.cpp simulation.cpp spawn_actions.cpp stream.cpp
    town.cpp victory.cpp)
target_link_libraries(hgn_triggers PUBLIC hgn_logic hgn_base hgn_port)
