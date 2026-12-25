add_library(hgn_ui STATIC bevel.cpp bindings.cpp body.cpp buttons.cpp calls.cpp cells.cpp complex_control.cpp control.cpp edit_box.cpp effects.cpp fonts.cpp label.cpp media.cpp scroll_bar.cpp selector.cpp sequence.cpp sprite.cpp water.cpp)
target_link_libraries(hgn_ui PUBLIC hgn_base hgn_port)
