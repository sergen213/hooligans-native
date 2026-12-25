#include "ui/control.h"
#include "base/cell.h"
#include "base/debug.h"
#include "ui/bevel.h"
#include "ui/body.h"
#include "ui/cells.h"
#include "ui/fonts.h"
#include "ui/label.h"
#include "ui/tables.h"
#include <algorithm>

namespace hgn::ui::control {
XIIIControl* construct(XIIIControl* c) {
    sprite::construct(c);
    use_table(c, tables::kControl);
    c->side_of_cell = c->thickness = c->dialog_role = c->size = c->label_distance = c->bevel_width = 0;
    c->bevel_style = c->bevel_sides = 0;
    c->label.value = c->bevel.value = c->popup.value = c->hot_mouse.value = c->organization.value = 0;
    c->shortcut_key = c->shortcut_modifiers = 0;
    c->enabled = c->changed = c->can_focus = c->focused = false;
    c->drag_state = XIIIControl::kFixed;
    c->press_x = c->press_y = 0;
    c->receives = 0;
    c->label_side = XIIIControl::kTop;
    c->draggable = c->receives_many = 1;
    return c;
}
void do_free(XIIIControl* c) {
    destroy(c->organization);
    sprite::do_free(c);
}
void do_clear(XIIIControl* c) {
    if (c->organization) c->organization->clear();
    call(c, XIIIControl::kSetShortcut, 0, 0);
    c->end_reference_to(c->hot_mouse.get());
    c->hot_mouse.value = 0;
    destroy(c->popup);
    c->focused = c->changed = c->enabled = false;
    c->drag_state = XIIIControl::kFixed;
    c->draggable = 1;
    c->press_x = c->press_y = 0;
    c->receives = 0;
    c->receives_many = 1;
    sprite::do_clear(c);
}
void do_abort_reference_to(XIIIControl* c, XIIIObject* object) {
    sprite::do_abort_reference_to(c, object);
    if (c->organization) destroy_object(c->organization->find_data(guest::to_guest(object)));
    forget(c->label, object) || forget(c->bevel, object) || forget(c->popup, object) || forget(c->hot_mouse, object);
}
void dump_fields(XIIIControl* c) {
    XIIIList::Own::dump_fields(c);
    debug(", Enabled={}, Changed={} Focusable={}, Focused={}, fHotMouse={:08X}", int(c->enabled), int(c->changed), int(c->can_focus), int(c->focused), c->hot_mouse.value);
    if (!c->hot_mouse) return;
    debug(":{}", c->hot_mouse->class_name());
    if (c->hot_mouse->name) debug(":{}", c->hot_mouse->name.get());
}

// ---- state ---------------------------------------------------------------------------------------------
void complete(XIIIControl* c) {
    call(c, XIIIControl::kDoComplete);
    call(c, XIIIControl::kOnComplete);
}
void do_complete(XIIIControl* c) {
    if (c->bevel || !c->bevel_width || !c->bevel_style || !c->bevel_sides) return;
    XIIICell* const cell = c->cell();
    if (cell->append(call<XIIINode*>(c, XIIIControl::kSetBevel, call<addr>(c, XIIIControl::kCreateBevel)))) bevel::set_up(static_cast<Bevel*>(c->bevel.get()), c, c->bevel_style, c->bevel_sides);
}
void enable(XIIIControl* c) {
    if (c->enabled || !call<bool>(c, XIIIControl::kCanEnable)) return;
    c->enabled = true;
    call(c, XIIIControl::kShowCaption);
    call(c, XIIIControl::kDoEnableBodyParts);
    call(c, XIIIControl::kDoEnable);
    if (c->enabled) call(c, XIIIControl::kOnEnable);
}
void disable(XIIIControl* c) {
    if (!call<bool>(c, XIIIControl::kCanDisable)) return;
    if (c->focused && c->list) c->cell()->focus_next(c, true);
    if (c->focused) leave(c, nullptr);
    c->enabled = false;
    call(c, XIIIControl::kShowCaption);
    call(c, XIIIControl::kDoDisableBodyParts);
    call(c, XIIIControl::kDoDisable);
    if (!c->enabled) call(c, XIIIControl::kOnDisable);
}
bool is_enabled(XIIIControl* c) { return c->enabled; }
void do_prevent(XIIIControl* c) {
    if (c->focused) leave(c, nullptr);
    sprite::for_body<&XIIIAnimator::prevent_animation>(c);
}
bool enter(XIIIControl* c, XIIIControl* previous) {
    if (!c->enabled || c->focused || !c->can_focus) return false;
    c->focused = true;
    call(c, XIIINode::kMoveToLast);
    call(c, XIIIControl::kShowCaption);
    call(c, XIIIControl::kDoEnter, previous);
    if (c->focused) call(c, XIIIControl::kOnEnter, previous);
    return true;
}
bool leave(XIIIControl* c, XIIIControl* next) {
    if (!c->focused || !call<bool>(c, XIIIControl::kCanLeave, next)) return false;
    c->focused = false;
    call(c, XIIIControl::kShowCaption);
    call(c, XIIIControl::kDoLeave, next);
    if (!c->focused) call(c, XIIIControl::kOnLeave, next);
    return true;
}
void focus(XIIIControl* c) {
    if (!c->list) return;
    XIIIControl* previous = nullptr;
    for (XIIINode* node = c->list->first.get(); node; node = node->next.get()) {
        auto* const other = node == c ? nullptr : object_cast<XIIIControl>(node);
        if (other && leave(other, c)) previous = other;
    }
    enter(c, previous);
}
bool can_leave(XIIIControl* c, XIIIControl*) { return c->can_focus; }
void set_focusable(XIIIControl* c, bool on) { c->can_focus = on; }

// ---- actions -------------------------------------------------------------------------------------------
void execute(XIIIControl* c) {
    call(c, XIIIControl::kBeforeExecute);
    if (!call<bool>(c, XIIIControl::kOnValidate, call<bool>(c, XIIIControl::kDoValidate))) return;
    call(c, XIIIControl::kDoExecute);
    call(c, XIIIControl::kOnExecute);
    call(c, XIIIControl::kAfterExecute);
}
void after_execute(XIIIControl* c) {
    if (c->dialog_role != XIIIControl::kAcceptsDialog && c->dialog_role != XIIIControl::kRejectsDialog) return;
    auto* const dialog = c->member_of ? object_cast<XIIIDialogBox>(c->member_of->owner.get()) : nullptr;
    if (!dialog) return;
    if (c->dialog_role == XIIIControl::kRejectsDialog) return reject(dialog);
    if (dialog->default_button.get() == c) {
        accept(dialog);
        execute(dialog);
    } else if (dialog->default_button) {
        accept(dialog->default_button.get());
        execute(dialog->default_button.get());
    }
}
bool on_validate(XIIIControl*, bool valid) { return valid; }
void pop_up(XIIIControl* c) {
    if (!c->animating || !c->enabled) return;
    call(c, XIIIControl::kDoPopUp);
    call(c, XIIIControl::kOnPopUp);
}
void do_pop_up(XIIIControl* c) {
    if (!c->popup) return;
    const Point mouse = cursor_position();
    pop_up_at(static_cast<XIIIItem*>(c->popup.get()), sprite::x_in_cell(c, mouse.x), sprite::y_in_cell(c, mouse.y));
}
void set_changed(XIIIControl* c, bool changed) { c->changed = changed; }
void change(XIIIControl* c) {
    call(c, XIIIControl::kSetChanged, true);
    call(c, XIIIControl::kDoChange);
}
void accept(XIIIControl* c) {
    call(c, XIIIControl::kDoAccept);
    call(c, XIIIControl::kOnAccept);
}
void reject(XIIIControl* c) {
    call(c, XIIIControl::kDoReject);
    call(c, XIIIControl::kOnReject);
}
XIIIObject* register_object(XIIIControl* c, XIIIObject* object) {
    if (!c->organization) c->organization.value = guest::to_guest(create<XIIIList, organization::construct>());
    if (!c->organization || !organization::add(c->organization.get(), object)) return nullptr;
    call(c, XIIIControl::kDoRegister, object);
    call(c, XIIIControl::kOnRegister, object);
    return object;
}
XIIIObject* set_popup(XIIIControl* c, XIIIObject* item) { return change_reference(c, c->popup, item && static_cast<XIIIItem*>(item)->is_popup ? item : nullptr); }
XIIINode* set_hot_mouse(XIIIControl* c, XIIINode* mouse) { return change_reference(c, c->hot_mouse, mouse); }
void set_shortcut(XIIIControl* c, uint32_t key, uint32_t modifiers) {
    c->shortcut_key = key;
    c->shortcut_modifiers = modifiers;
}

// ---- drag and drop -------------------------------------------------------------------------------------
bool set_dragging(XIIIControl* c, bool on) {
    if (c->drag_state != XIIIControl::kFixed) c->drag_state = !c->draggable ? XIIIControl::kFixed : on ? XIIIControl::kIsDragged : XIIIControl::kCanBeDragged;
    return sprite::set_dragging(c, on);
}
bool skip_dragging_request(XIIIControl* c) {
    if (c->drag_state != XIIIControl::kDragRequested) return false;
    c->drag_state = XIIIControl::kCanBeDragged;
    call(c, XIIIControl::kDoSkipDraggingRequest);
    return true;
}
void set_draggable(XIIIControl* c, bool again) {
    c->draggable = again;
    if (c->drag_state == XIIIControl::kFixed) c->drag_state = c->dragging ? XIIIControl::kIsDragged : XIIIControl::kCanBeDragged;
}
void fix(XIIIControl* c) { c->drag_state = XIIIControl::kFixed; }
XIIISprite* find_receiver(XIIIControl* c) {
    if (XIIISprite* const receiver = sprite::find_receiver(c)) return receiver;
    const addr own = c->data;
    for (addr region = own ? platform::last_region() : 0; region; region = platform::previous_region(region)) {
        const addr under = region != own ? platform::compare_region(region, own) : 0;
        auto* const other = object_cast<XIIISprite>(guest::ptr(under));
        if (other && call<bool>(other, XIIISprite::kCanReceive, c)) return other;
    }
    return nullptr;
}
bool can_receive(XIIIControl* c, XIIISprite*) { return c->receives != 0; }
void do_receive(XIIIControl* c, XIIISprite*) { if (!c->receives_many) c->receives = 0; }
void set_receives(XIIIControl* c, bool many) {
    c->receives_many = many;
    c->receives = 1;
}

// ---- label and bevel -----------------------------------------------------------------------------------
XIIISprite* set_label(XIIIControl* c, XIIISprite* label) {
    if (!c->body) return c->label.get();
    if (c->label) {
        body::detach(c->body.get(), c->label.get());
        c->end_reference_to(c->label.get());
        c->label.value = 0;
    }
    if (!label || !body::attach(c->body.get(), label)) return c->label.get();
    c->label.value = guest::to_guest(label);
    c->refer_to(label);
    if (object_cast<XIIIButton>(c)) call(c, XIIIControl::kSetFocusable, bool(c->uses_input));
    if (c->prevented) c->label->prevent_animation();
    else if (c->animating) c->label->start_animation();
    call(c, XIIIControl::kShowCaption);
    call(c, XIIIControl::kInitializeLabel);
    return c->label.get();
}
XIIINode* create_label(XIIINode*) { return create<Label, label::construct>(); }
namespace {
// A new label in the cell of the control, before it has a place.
Label* new_label(XIIIControl* c) {
    if (c->label || !the_engine()->font || !c->list) return nullptr;
    auto* const label = call<Label*>(c, XIIIControl::kCreateLabel);
    if (!label || c->list->append(label)) return label;
    destroy_object(label);
    return nullptr;
}
} // namespace
XIIISprite* add_label(XIIIControl* c, int32_t left, int32_t top, int32_t width, int32_t lines) {
    Label* const label = new_label(c);
    if (!label) return nullptr;
    XIIIFontNode* const font = label_font();
    label->create(left, top, width, std::max(lines, 1) * font->height, &font->paper, font, true);
    if (call<addr>(c, XIIIControl::kSetLabel, label)) return label;
    destroy_object(label);
    return nullptr;
}
XIIISprite* attach_label_at(XIIIControl* c, int32_t left, int32_t top, int32_t width, const char* caption) {
    if (!call<addr>(c, XIIIControl::kAddLabel, left, top, width, 1)) return nullptr;
    call<addr>(c, XIIIControl::kSetCaption, caption);
    call(c, XIIIControl::kShowCaption);
    return c->label.get();
}
XIIISprite* attach_label_of_width(XIIIControl* c, int32_t width, const char* caption) {
    Label* const label = new_label(c);
    if (!label) return nullptr;
    XIIIFontNode* const font = label_font();
    call(label, XIIIPage::kSetFont, font);
    call<addr>(label, XIIIControl::kSetCaption, caption);
    port::Temporary<Bounds> place;
    place->width = width;
    place->height = font->height;
    if (find_place_of(c, label, &place->left, &place->top, &place->width, &place->height, true, true)) {
        label->create(place->left, place->top, place->width, place->height, &font->paper, font, true);
        if (call<addr>(c, XIIIControl::kSetLabel, label)) return label;
    }
    destroy_object(label);
    return nullptr;
}
XIIISprite* attach_label(XIIIControl* c, const char* caption) { return call<XIIISprite*>(c, XIIIControl::kAttachLabelOfWidth, 0, caption); }
addr set_caption(XIIIControl* c, const char* caption) { return c->label ? call<addr>(c->label.get(), XIIIControl::kSetCaption, caption) : 0; }
void show_caption(XIIIControl* c) {
    auto* const label = static_cast<Label*>(c->label.get());
    if (!label) return;
    if (!c->enabled) label::show_dimmed(label);
    else if (c->focused) label::show_hilited(label);
    else label::show_activated(label);
}
XIIISprite* set_bevel(XIIIControl* c, XIIISprite* bevel) { return change_reference(c, c->bevel, bevel); }
XIIINode* create_bevel(XIIINode*) { return create<Bevel, bevel::construct>(); }
int32_t set_size(XIIIControl* c, int32_t size) { return size > 0 ? c->size = size : c->size; }
int32_t set_bevel_width(XIIIControl* c, int32_t width) {
    if (width < 0) return c->bevel_width;
    c->label_distance = 2 * width;
    return c->bevel_width = width;
}
void set_usual_bevel(XIIIControl* c) {
    call(c, XIIIControl::kSetBevelWidth, int32_t(the_engine()->bevel_width));
    call(c, XIIIControl::kSetBevelStyle, int32_t(the_engine()->bevel_style));
    call(c, XIIIControl::kSetBevelSides, int32_t(bevel::kAllSides));
}
void set_no_bevel(XIIIControl* c) { for (const uint32_t slot : {XIIIControl::kSetBevelWidth, XIIIControl::kSetBevelStyle, XIIIControl::kSetBevelSides}) call(c, slot, 0); }

// ---- place of a scroll bar or a label ------------------------------------------------------------------
bool find_place(XIIIControl* c, XIIISprite* part, int32_t* left, int32_t* top, int32_t* width, int32_t* height, int32_t* own_left, int32_t* own_top, int32_t* own_width, int32_t* own_height, bool with_body,
    bool all_sequences) {
    if (!part || !the_engine()) return false;
    *own_left = *own_top = *own_width = *own_height = 0;
    call(c, XIIISprite::kGetMaximumBounds, own_left, own_top, own_width, own_height, with_body, all_sequences);
    return call<bool>(c, XIIIControl::kCalculateBounds, part, left, top, width, height, int32_t(*own_left), int32_t(*own_top), int32_t(*own_width), int32_t(*own_height));
}
bool find_place_of(XIIIControl* c, XIIISprite* part, int32_t* left, int32_t* top, int32_t* width, int32_t* height, bool with_body, bool all_sequences) {
    port::Temporary<Bounds> own;
    return find_place(c, part, left, top, width, height, &own->left, &own->top, &own->width, &own->height, with_body, all_sequences);
}
bool calculate_bounds(XIIIControl* c, XIIISprite* part, int32_t* left, int32_t* top, int32_t* width, int32_t* height, int32_t own_left, int32_t own_top, int32_t own_width, int32_t own_height) {
    if (const auto* const bar = object_cast<XIIIScrollBar>(part)) {
        if (bar->horizontal) {                    // below
            *left = own_left;
            *top = c->label_distance + own_height + own_top;
            *width = own_width;
        } else {                                  // on the right
            *left = c->label_distance + own_width + own_left;
            *top = own_top;
            *height = own_height;
        }
        return true;
    }
    const auto* const label = object_cast<Label>(part);
    if (!label) return false;
    const XIIIFontNode* const font = label->text_font.get();
    const auto width_of_caption = [&] { return font->gap + font::text_width(font, label->caption.get(), true); };
    if (!*height) *height = font->height;
    const int32_t middle = own_height / 2 - *height / 2 + own_top;
    switch (c->label_side) {
    case XIIIControl::kLeft:
        if (!*width) *width = width_of_caption();
        *left = own_left - c->label_distance - *width;
        *top = middle;
        return true;
    case XIIIControl::kTop:
        *left = own_left;
        *top = own_top - c->label_distance - *height;
        if (!*width) *width = own_width;
        return true;
    case XIIIControl::kRight:
        if (!*width) *width = width_of_caption();
        *left = c->label_distance + own_width + own_left;
        *top = middle;
        return true;
    case XIIIControl::kBottom:
        *left = own_left;
        *top = c->label_distance + own_height + own_top;
        if (!*width) *width = own_width;
        return true;
    }
    return false;
}
XIIIObject* place_part(XIIIControl* c, XIIISprite* part) {
    auto* const label = static_cast<XIIIControl*>(c->label.get());
    if (!label) return nullptr;
    port::Temporary<Bounds> place;
    if (!find_place_of(label, part, &place->left, &place->top, &place->width, &place->height, false, true)) return nullptr;
    part->set_location(place->left, place->top);
    return register_object(label, part);
}
void place_at_side(XIIIControl* c, int32_t side, int32_t thickness, bool like_menu, int32_t* left, int32_t* top, int32_t* width, int32_t* height) {
    if (!side) return;
    const XIIICell* const cell = c->cell();
    const auto* const complex = object_cast<XIIIComplexCell>(cell);
    const XIIIItem* const menu = like_menu && complex ? complex->menu.get() : nullptr;
    const XIIIControl* const first = menu && menu->first ? static_cast<XIIIItem*>(menu->first.get())->control.get() : nullptr;
    call(c, XIIIControl::kSetBevelWidth, first ? int32_t(first->bevel_width) : int32_t(the_engine()->bevel_width));
    call(c, XIIIControl::kSetBevelStyle, first ? int32_t(menu->bevel_style) : int32_t(the_engine()->bevel_style));
    call(c, XIIIControl::kSetSide, side);
    call(c, XIIIControl::kSetThickness, thickness);
    const Bounds room = complex ? Bounds{complex->free_left, complex->free_top, complex->free_width, complex->free_height} : Bounds{0, 0, cell->width, cell->height};
    const int32_t bevel = c->bevel_width;
    if (side < 1 || side > 4) return;
    *left = room.left + bevel;
    *top = room.top + bevel;
    if (side - 1 == XIIIControl::kRight) *left = room.left + room.width - thickness - (complex ? bevel : 2 * bevel); // not the same distance, as in the original
    if (side - 1 == XIIIControl::kBottom) *top = room.top + room.height - thickness - (complex ? bevel : 2 * bevel);
    const bool beside = side - 1 == XIIIControl::kLeft || side - 1 == XIIIControl::kRight;
    *width = beside ? thickness : room.width - 2 * bevel;
    *height = beside ? room.height - 2 * bevel : thickness;
}

// ---- input ---------------------------------------------------------------------------------------------
namespace {
void leave_hot_mouse(const XIIIControl* c) {
    XIIIEngine* const engine = the_engine();
    if (c->hot_mouse && c->hot_mouse.value == engine->mouse.value) call<addr>(engine, XIIIEngine::kSetMouse, engine->first_mouse());
}
// Some keys count as another key too. The menu key itself is not passed on.
template <uint32_t Event> bool key_event(XIIIControl* c, Input* input, bool* menu) {
    *menu = input->key == key::kMenu;
    if (*menu) return true;
    const bool done = sprite::input_event<Event>(c, input);
    struct Key { uint32_t key, flags; };
    port::Temporary<Key> other;
    if (!platform::map_control_keys(input->key, input->flags, &other->key, &other->flags)) return done;
    *menu = other->key == key::kMenu;
    if (*menu) return true;
    input->flags = other->flags;
    input->key = other->key;
    return sprite::input_event<Event>(c, input) | done;
}
} // namespace
bool key_down(XIIIControl* c, Input* input) {
    bool menu;
    return key_event<XIIIEngine::kKeyDown>(c, input, &menu);
}
bool key_up(XIIIControl* c, Input* input) {
    bool menu;
    const bool done = key_event<XIIIEngine::kKeyUp>(c, input, &menu);
    if (menu) pop_up(c);
    return done;
}
bool do_key_down(XIIIControl* c, Input* input) {
    if (!c->enabled) return false;
    const uint32_t modifiers = input->flags & key::kModifiers;
    if (c->shortcut_key && input->key == c->shortcut_key && modifiers == c->shortcut_modifiers) {
        accept(c);
        execute(c);
        return true;
    }
    if (!c->focused || input->key != key::kTab || !c->list) return false;
    if (modifiers == key::kShift) c->cell()->focus_previous(c, true);
    else if (!modifiers) c->cell()->focus_next(c, true);
    else return false;
    return true;
}
bool do_mouse_click(XIIIControl* c, Input* input) {
    if (!c->mouse_inside) return false;
    if (input->flags & key::kRightButton) pop_up(c);
    return true;
}
bool do_mouse_double_click(XIIIControl* c, Input*) { return c->mouse_inside; }
bool do_mouse_down(XIIIControl* c, Input*) {
    if (!c->mouse_inside) return false;
    if (!c->enabled) return true;
    if (!c->focused && c->can_focus) focus(c);
    if (c->drag_state == XIIIControl::kCanBeDragged) {
        c->drag_state = XIIIControl::kDragRequested;
        const Point mouse = cursor_position();
        c->press_x = mouse.x;
        c->press_y = mouse.y;
    }
    return true;
}
bool do_mouse_up(XIIIControl* c, Input*) {
    if (c->dragging) {
        sprite::drop(c);
        return true;
    }
    skip_dragging_request(c);
    return false;
}
bool do_mouse_move(XIIIControl* c, Input* input) {
    if (!c->mouse_inside) {
        leave_hot_mouse(c);
        return false;
    }
    if (!c->enabled) return true;
    if (c->hot_mouse && c->hot_mouse.value != the_engine()->mouse.value) call<addr>(the_engine(), XIIIEngine::kSetMouse, c->hot_mouse.get());
    if (!c->dragging && c->drag_state == XIIIControl::kDragRequested && input->flags & key::kAnyButton && c->mouse_inside) {
        sprite::drag(c, c->press_x, c->press_y);
        if (c->dragging) return true;
    }
    skip_dragging_request(c);
    return true;
}
bool do_mouse_leave(XIIIControl* c, Input*) {
    const bool skipped = skip_dragging_request(c), hot = c->hot_mouse && c->hot_mouse.value == the_engine()->mouse.value;
    leave_hot_mouse(c);
    return skipped || hot;
}
} // namespace hgn::ui::control
