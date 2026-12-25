#pragma once
// XIIIComplexControl: a control with scroll bars and a button to read its content again, that can tell another one about a change.
#include "ui/control.h"

namespace hgn::ui::complex_control {
void do_complete(XIIIComplexControl*);
XIIIScrollBar* set_horizontal_bar(XIIIComplexControl*, XIIIScrollBar*);
XIIIScrollBar* set_vertical_bar(XIIIComplexControl*, XIIIScrollBar*);
XIIINode* new_scroll_bar(XIIINode*);
XIIIScrollBar* create_horizontal_bar(XIIIComplexControl*); // below; null when there is one already
XIIIScrollBar* create_vertical_bar(XIIIComplexControl*);
void scroll_horizontal(XIIIComplexControl*, int32_t x);
void scroll_vertical(XIIIComplexControl*, int32_t y);
void scroll_in_view(XIIIComplexControl*);         // so that the important part can be seen
XIIIButton* set_refresh_button(XIIIComplexControl*, XIIIButton*);
XIIINode* new_refresh_button(XIIINode*);
XIIIButton* create_refresh_button(XIIIComplexControl*, int32_t left, int32_t top);
XIIIButton* place_refresh_button(XIIIComplexControl*); // beside the label
void refresh(XIIIComplexControl*);
void cascade(XIIIComplexControl*);
XIIIComplexControl* set_cascade_receiver(XIIIComplexControl*, XIIIComplexControl*, bool now);
} // namespace hgn::ui::complex_control
