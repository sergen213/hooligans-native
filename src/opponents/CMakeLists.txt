add_library(hgn_opponents STATIC bindings.cpp bomb.cpp bot.cpp command.cpp cordon.cpp crew.cpp debug_picture.cpp drive.cpp fights.cpp game.cpp knowledge.cpp listeners.cpp map.cpp map_bindings.cpp master_mind.cpp mind_bindings.cpp objective.cpp objective_bindings.cpp objectives.cpp
    police.cpp proposition.cpp proposition_bindings.cpp propositions.cpp push_obstacle.cpp self_defence.cpp situation.cpp task.cpp task_bindings.cpp task_class_bindings.cpp tasks.cpp tools.cpp)
target_link_libraries(hgn_opponents PUBLIC hgn_logic hgn_base hgn_port)
