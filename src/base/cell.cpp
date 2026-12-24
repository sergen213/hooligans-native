#include "base/cell.h"
#include "base/debug.h"
#include "base/engine.h"
#include <algorithm>

namespace hgn::base {
// ---- XIIICommandNode -----------------------------------------------------------------------------------
bool XIIICommandNode::execute(uint32_t now) {
    if (now < frame) return false;
    port::virtual_call<void>(this, kDoExecute);
    return true;
}
void XIIICommandNode::Own::do_execute(XIIICommandNode* node) {
    switch (node->kind) {
    case kUser: port::virtual_call<void>(node, kDoUser); break;
    case kTerminate: port::virtual_call<void>(node, kDoTerminate); break;
    case kSequence: port::virtual_call<void>(node, kDoSequence); break;
    case kSprite: port::virtual_call<void>(node, kDoSprite); break;
    case kMotion: port::virtual_call<void>(node, kDoMotion); break;
    case kMedia: port::virtual_call<void>(node, kDoMedia); break;
    case kPrint: port::virtual_call<void>(node, kDoPrint); break;
    }
}
void XIIICommandNode::Own::do_terminate(XIIICommandNode*) { if (the_engine()) the_engine()->debug_and_exit(); }
void XIIICommandNode::Own::do_sequence(XIIICommandNode* node) {
    if (node->sequence && node->sequence->list) port::virtual_call<void>(node->sequence->list.get(), XIIISprite::kSelectSequence, node->sequence.get());
}
void XIIICommandNode::Own::do_sprite(XIIICommandNode* node) {
    constexpr uint32_t kSetSequenceRepeats = 82;  // of XIIISequenceList
    if (!node->sprite) return;
    if (node->repeats && node->sprite->sequences) port::virtual_call<void>(node->sprite->sequences.get(), kSetSequenceRepeats, int32_t(node->repeats));
    node->sprite->force_animation();
}
void XIIICommandNode::Own::do_motion(XIIICommandNode* node) {
    if (!node->sprite) return;
    port::virtual_call<void>(node->sprite.get(), XIIISprite::kSetMotion, int32_t(node->x), int32_t(node->y));
    if (node->duration) port::virtual_call<void>(node->sprite.get(), XIIISprite::kSetMotionDuration, int32_t(node->duration));
    node->sprite->start_motion();
}
void XIIICommandNode::Own::do_media(XIIICommandNode* node) { if (node->media) node->media->perform(XIIIMediaNode::Action(node->action), node->sprite.get()); }
void XIIICommandNode::Own::do_print(XIIICommandNode* node) {
    XIIICell* const cell = node->cell.get();
    if (!cell) return;
    cell->print(false);
    if (node->had_cursor) {
        node->had_cursor = false;
        the_engine()->show_cursor(true);
    }
    if (cell->contains(node->control.get())) node->control->focus();
    port::virtual_call<void>(the_engine(), XIIIEngine::kSetPrinting, false);
    port::virtual_call<void>(cell, XIIICell::kAfterPrinting);
}
void XIIICommandNode::Own::set_sprite(XIIICommandNode* node, XIIISprite* sprite, int32_t repeats) {
    node->sprite.value = guest::to_guest(sprite);
    node->repeats = repeats;
}
void XIIICommandNode::Own::set_motion(XIIICommandNode* node, XIIISprite* sprite, int32_t x, int32_t y, int32_t duration) {
    node->sprite.value = guest::to_guest(sprite);
    node->x = x;
    node->y = y;
    node->duration = duration < 0 ? 1 : duration;
}
void XIIICommandNode::define(uint32_t when, Kind what) {
    port::virtual_call<void>(this, kSetKind, int32_t(what));
    port::virtual_call<void>(this, kSetFrame, when);
}
void XIIICommandNode::Own::define_sequence(XIIICommandNode* node, uint32_t when, XIIIList* sequence) {
    node->define(when, kSequence);
    port::virtual_call<void>(node, kSetSequence, sequence);
}
void XIIICommandNode::Own::define_sprite(XIIICommandNode* node, uint32_t when, XIIISprite* sprite, int32_t repeats) {
    node->define(when, kSprite);
    port::virtual_call<void>(node, kSetSprite, sprite, repeats);
}
void XIIICommandNode::Own::define_motion(XIIICommandNode* node, uint32_t when, XIIISprite* sprite, int32_t x, int32_t y, int32_t duration) {
    node->define(when, kMotion);
    port::virtual_call<void>(node, kSetMotion, sprite, x, y, duration);
}
void XIIICommandNode::Own::define_media(XIIICommandNode* node, uint32_t when, int32_t action, XIIIMediaNode* media, XIIISprite* receiver) {
    if (!media) return;
    node->define(when, kMedia);
    port::virtual_call<void>(node, kSetAction, action);
    port::virtual_call<void>(node, kSetMedia, media);
    port::virtual_call<void>(node, kSetSprite, receiver, 0);
}
void XIIICommandNode::Own::define_print(XIIICommandNode* node, uint32_t when, XIIICell* cell) {
    if (!cell) return;
    XIIIEngine* const engine = the_engine();
    node->define(when, kPrint);
    port::virtual_call<void>(node, kSetCell, cell);
    port::virtual_call<void>(engine, XIIIEngine::kSetPrinting, true);
    if (engine->cursor_count) {
        node->had_cursor = true;
        engine->hide_cursor();
    }
    port::virtual_call<void>(node, kSetControl, cell->leave_all());
    port::virtual_call<void>(node->cell.get(), XIIICell::kBeforePrinting);
}

// ---- XIIICommandList -----------------------------------------------------------------------------------
void XIIICommandList::go_back(XIIINode* from, uint32_t now) {
    for (XIIINode* node = from; node && static_cast<XIIICommandNode*>(node)->frame >= now; node = node->previous.get()) port::virtual_call<void>(this, kSetCurrent, node);
}
void XIIICommandList::check(uint32_t now) {
    if (!first) return;
    if (current) go_back(current->previous.get(), now); // the clock can have been set back
    else if (once) rewind();
    else go_back(last.get(), now);
    while (current && current->execute(now)) {
        XIIINode* const next = current->next.get();
        if (once) destroy_object(current.get());
        port::virtual_call<void>(this, kSetCurrent, next);
    }
}
XIIICommandNode* XIIICommandList::insert(uint32_t when, XIIICommandNode* node) {
    if (!node || node->list) return nullptr;
    XIIINode* before = last.get();
    while (before && static_cast<XIIICommandNode*>(before)->frame > when) before = before->previous.get();
    return static_cast<XIIICommandNode*>(before ? insert_after(before, node) : insert_before(first.get(), node));
}
XIIICommandNode* XIIICommandList::add_user(uint32_t when, XIIICommandNode* node) {
    XIIICommandNode* const added = insert(when, node);
    if (added) port::virtual_call<void>(added, XIIICommandNode::kDefineUser, when);
    return added;
}
XIIICommandNode* XIIICommandList::add_print(uint32_t when, XIIICell* cell) {
    if (the_engine()->printing) return nullptr;
    XIIICommandNode* const added = insert(when, static_cast<XIIICommandNode*>(create_node()));
    if (added) port::virtual_call<void>(added, XIIICommandNode::kDefinePrint, when, cell);
    return added;
}
void XIIICommandList::Own::do_detach(XIIICommandList* list, XIIINode* node) {
    if (node == list->current.get()) port::virtual_call<void>(list, kSetCurrent, node->next.get());
}

// ---- XIIICell ------------------------------------------------------------------------------------------
void XIIICell::Own::do_free(XIIICell* cell) {
    destroy_object(cell->commands.get());
    cell->commands.value = 0;
    destroy_object(cell->controls.get());
    cell->controls.value = 0;
    XIIIAnimator::Own::do_free(cell);
}
void XIIICell::Own::do_clear(XIIICell* cell) {
    if (cell->commands) cell->commands->clear();
    if (cell->controls) cell->controls->clear();
    XIIIAnimator::Own::do_clear(cell);
}
void XIIICell::Own::do_abort_reference_to(XIIICell* cell, XIIIObject* object) { if (cell->controls) destroy_object(cell->controls->find_data(guest::to_guest(object))); }
void XIIICell::Own::do_attach(XIIICell* cell, XIIINode* node) {
    auto* const control = cell->controls ? object_cast<XIIIControl>(node) : nullptr;
    if (!control || cell->controls->find_data(guest::to_guest(control))) return;
    XIIINode* const entry = cell->controls->create_node();
    if (!entry) return;
    cell->controls->append(entry);
    entry->set_data(guest::to_guest(control));
    cell->refer_to(control);
}
XIIINode* XIIICell::Own::create_node(const Library& library, XIIICell*) {
    const addr sprite = allocate(0xbc);
    return sprite ? port::Original<XIIINode*(addr)>{library.module, 0x460fc0, port::Convention::Thiscall}(sprite) : nullptr;
}
void XIIICell::Own::load(XIIICell* cell) {
    cell->do_unload();
    cell->set_data(platform::create_viewport(cell->left, cell->top, cell->width, cell->height));
}
void XIIICell::Own::do_unload(XIIICell* cell) {
    cell->stop_animation();
    if (!cell->data) return;
    platform::destroy_viewport(cell->data);
    cell->set_data(0);
}
void XIIICell::Own::set_bounds(XIIICell* cell, int32_t left, int32_t top, int32_t width, int32_t height) {
    if (width <= 0 || height <= 0) return;
    const bool same_size = width == cell->width && height == cell->height;
    if (cell->data && !same_size) {
        platform::destroy_viewport(cell->data);
        cell->set_data(0);
    }
    cell->left = left;
    cell->top = top;
    if (cell->data && same_size) return platform::move_viewport(cell->data, left, top);
    cell->width = width;
    cell->height = height;
    cell->set_data(platform::create_viewport(left, top, width, height));
    if (!cell->virtual_width) cell->virtual_width = cell->width;
    if (!cell->virtual_height) cell->virtual_height = cell->height;
    for (XIIINode* sprite = cell->first.get(); sprite; sprite = sprite->next.get()) static_cast<XIIISprite*>(sprite)->redraw = true;
}
void XIIICell::Own::set_virtual_size(XIIICell* cell, int32_t width, int32_t height) {
    if (width == cell->width && height == cell->height) return; // a mistake of the original: the old virtual size stays
    cell->virtual_width = std::max<int32_t>(width, cell->width);
    cell->virtual_height = std::max<int32_t>(height, cell->height);
    port::virtual_call<void>(cell, kScrollTo, int32_t(cell->offset_x), int32_t(cell->offset_y));
}
void XIIICell::Own::scroll_to(XIIICell* cell, int32_t x, int32_t y) {
    const int32_t old_x = cell->offset_x, old_y = cell->offset_y;
    if (!cell->virtual_width || !cell->virtual_height || (x == old_x && y == old_y)) return;
    const auto limit = [](int32_t place, int32_t size, int32_t virtual_size) { return place < 0 ? 0 : place + size > virtual_size ? virtual_size - size : place; };
    x = limit(x, cell->width, cell->virtual_width);
    y = limit(y, cell->height, cell->virtual_height);
    if (x == old_x && y == old_y) return;
    cell->offset_x = x;
    cell->offset_y = y;
    if (!port::virtual_call<bool>(cell, kOnVirtualScroll, old_x, old_y)) return;
    for (XIIINode* node = cell->first.get(); node; node = node->next.get()) {
        auto* const sprite = static_cast<XIIISprite*>(node);
        const Frame* const frame = sprite->frame.get();
        const XIIIGraphicNode* const graphic = frame ? frame->graphic() : nullptr;
        if (graphic) port::virtual_call<void>(sprite, XIIISprite::kInvalidate, sprite->left + frame->left + graphic->blit.left, sprite->top + frame->top + graphic->blit.top, int32_t(graphic->width), int32_t(graphic->height));
    }
}
XIIISprite* XIIICell::add_sprite(int32_t x, int32_t y) {
    auto* const sprite = static_cast<XIIISprite*>(create_node());
    port::virtual_call<void>(sprite, XIIISprite::kSetLocation, x, y);
    return static_cast<XIIISprite*>(append(sprite));
}

void XIIICell::Own::do_activate(XIIICell* cell) {
    if (!cell->list) debug("XIIICell::DoActivate() The cell is not appended to a level (Cell={})\n", name_of(cell));
    if (!cell->has_size()) debug("XIIICell::DoActivate() The cell is has an invalid size (Cell={}, Width={}, Height={})\n", name_of(cell), int32_t(cell->width), int32_t(cell->height));
    for (XIIINode* n = cell->controls ? cell->controls->first.get() : nullptr; n; n = n->next.get()) if (n->data) guest::ptr<XIIIControl>(n->data)->complete();
}
bool XIIICell::Own::can_start(XIIICell* cell) {
    if (!cell->list) debug("XIIICell::CanStartAnimation() The cell is not appended to a level (Cell={})\n", name_of(cell));
    else if (!cell->has_size()) debug("XIIICell::CanStartAnimation() The cell is has an invalid size (Cell={}, Width={}, Height={})\n", name_of(cell), int32_t(cell->width), int32_t(cell->height));
    return cell->list && cell->has_size();
}
void XIIICell::Own::do_select_frame(XIIICell* cell) {
    if (cell->commands) cell->commands->check(cell->frame_counter);
    XIIIAnimator::Own::do_select_frame(cell);
}
namespace {
template <class F> void for_each_graphic(const XIIICell* cell, F f) {
    const auto children = [](XIIINode* list) { return static_cast<XIIIList*>(list)->first.get(); };
    for (XIIINode* sprite = cell->first.get(); sprite; sprite = sprite->next.get())
        for (XIIINode* sequence = children(sprite); sequence; sequence = sequence->next.get())
            for (XIIINode* frame = children(sequence); frame; frame = frame->next.get()) if (frame->data) f(static_cast<Frame*>(frame)->graphic());
}
} // namespace
void XIIICell::Own::do_start(XIIICell* cell) {
    if (cell->commands) cell->commands->rewind();
    for_each_graphic(cell, [](XIIIGraphicNode* graphic) { if (!graphic->device_context) graphic->device_context = platform::select_graphic(graphic->data); });
    XIIIAnimator::Own::do_start(cell);
}
void XIIICell::Own::do_stop(XIIICell* cell) {
    for_each_graphic(cell, [](XIIIGraphicNode* graphic) {
        if (graphic->device_context) platform::unselect_graphic(graphic->device_context);
        graphic->device_context = 0;
    });
    XIIIAnimator::Own::do_stop(cell);
}

// ---- focus ---------------------------------------------------------------------------------------------
namespace {
XIIIControl* control_of(const XIIINode* node) { // null when it is not in a cell any more
    auto* const control = guest::ptr<XIIIControl>(node->data);
    return control && control->list ? control : nullptr;
}
bool takes_focus(const XIIIControl* c, bool no_options) { return c && c->enabled && c->can_focus && c->animating && !(no_options && object_cast<XIIIOption>(c)); }
} // namespace
XIIIControl* XIIICell::disable_all() {
    XIIIControl* const focused = port::virtual_call<XIIIControl*>(this, kGetFocus);
    for (XIIINode* node = controls ? controls->last.get() : nullptr; node; node = node->previous.get()) if (XIIIControl* const control = control_of(node)) control->disable();
    return focused;
}
XIIIControl* XIIICell::enable_all(XIIIControl* focus) {
    if (!controls) return nullptr;
    for (XIIINode* node = controls->first.get(); node; node = node->next.get()) if (XIIIControl* const control = control_of(node)) control->enable();
    if (focus && focus->can_focus && focus->animating && controls->find_data(guest::to_guest(focus))) {
        focus->focus();
        if (focus->focused) return focus;
    }
    if (XIIIControl* const focused = port::virtual_call<XIIIControl*>(this, kGetFocus)) return focused;
    return focus_first(true);
}
XIIIControl* XIIICell::Own::get_focus(XIIICell* cell) {
    for (XIIINode* node = cell->controls ? cell->controls->first.get() : nullptr; node; node = node->next.get()) if (XIIIControl* const control = control_of(node); control && control->focused) return control;
    return nullptr;
}
// The first control that can have the focus. The search ends in front of `end`.
XIIIControl* XIIICell::find_focus(XIIINode* start, port::Ptr<XIIINode> XIIINode::* direction, bool no_options, const XIIIControl* end, bool* reached_end) const {
    for (XIIINode* node = start; node; node = (node->*direction).get()) {
        if (end && guest::ptr<XIIIControl>(node->data) == end) { *reached_end = true; return nullptr; }
        if (XIIIControl* const control = control_of(node); takes_focus(control, no_options)) return control;
    }
    return nullptr;
}
XIIIControl* XIIICell::Own::get_first_focus(XIIICell* cell, bool no_options) { return cell->controls ? cell->find_focus(cell->controls->first.get(), &XIIINode::next, no_options, nullptr, nullptr) : nullptr; }
XIIIControl* XIIICell::Own::get_last_focus(XIIICell* cell, bool no_options) { return cell->controls ? cell->find_focus(cell->controls->last.get(), &XIIINode::previous, no_options, nullptr, nullptr) : nullptr; }
XIIIControl* XIIICell::turn_focus(XIIIControl* from, port::Ptr<XIIINode> XIIINode::* direction, port::Ptr<XIIINode> XIIIList::* wrap, bool no_options) {
    if (!controls || !from) return nullptr;
    XIIINode* const entry = controls->find_data(guest::to_guest(from));
    if (!entry) return nullptr;
    bool all = false;
    XIIIControl* const found = find_focus((entry->*direction).get(), direction, no_options, from, &all);
    return found ? found : find_focus((controls.get()->*wrap).get(), direction, no_options, from, &all);
}
XIIIControl* XIIICell::Own::get_previous_focus(XIIICell* cell, XIIIControl* from, bool no_options) { return cell->turn_focus(from, &XIIINode::previous, &XIIIList::last, no_options); }
XIIIControl* XIIICell::Own::get_next_focus(XIIICell* cell, XIIIControl* from, bool no_options) { return cell->turn_focus(from, &XIIINode::next, &XIIIList::first, no_options); }
XIIIControl* XIIICell::focus_first(bool no_options) {
    XIIIControl* const control = port::virtual_call<XIIIControl*>(this, kGetFirstFocus, no_options);
    if (control) control->focus();
    return control;
}
XIIIControl* XIIICell::focus_previous(XIIIControl* from, bool no_options) {
    XIIIControl* const control = from ? port::virtual_call<XIIIControl*>(this, kGetPreviousFocus, from, no_options) : nullptr;
    if (control) control->focus();
    return control;
}
XIIIControl* XIIICell::focus_next(XIIIControl* from, bool no_options) {
    XIIIControl* const control = from ? port::virtual_call<XIIIControl*>(this, kGetNextFocus, from, no_options) : nullptr;
    if (control) control->focus();
    return control;
}
XIIIControl* XIIICell::leave_all() {
    XIIIControl* found = nullptr;
    for (XIIINode* node = controls ? controls->first.get() : nullptr; node; node = node->next.get()) {
        XIIIControl* const control = control_of(node);
        if (!control) continue;
        if (control->focused && control->animating && !found) found = control;
        control->leave(nullptr);
    }
    return found;
}
void XIIICell::print(bool later) {
    if (later) { if (commands) commands->add_print(frame_counter + 2, this); }
    else if (!platform::print_viewport(data)) port::virtual_call<void>(this, kOnPrintError);
}

XIIICommandNode* construct_command_node(const Library& library, XIIICommandNode* node) {
    construct_xiii_node(library, node);
    node->table = library.at(library.command_node);
    std::memset(reinterpret_cast<char*>(node) + sizeof(XIIINode), 0, sizeof(XIIICommandNode) - sizeof(XIIINode));
    return node;
}
XIIICommandNode* create_command_node(const Library& library, XIIIList*) {
    const auto node = guest::ptr<XIIICommandNode>(allocate(sizeof(XIIICommandNode)));
    return node ? construct_command_node(library, node) : nullptr;
}
XIIICommandList* construct_command_list(const Library& library, XIIICommandList* list) {
    construct_xiii_list(library, list);
    list->table = library.at(library.command_list);
    list->current.value = 0;
    list->once = false;
    return list;
}
XIIICell* construct_cell(const Library& library, XIIICell* cell) {
    construct_animator(library, cell);
    cell->table = library.at(library.cell);
    const auto controls = guest::ptr<XIIIList>(allocate(sizeof(XIIIList)));
    cell->controls.value = controls ? guest::to_guest(construct_xiii_list(library, controls)) : 0;
    const auto commands = guest::ptr<XIIICommandList>(allocate(sizeof(XIIICommandList)));
    cell->commands.value = commands ? guest::to_guest(construct_command_list(library, commands)) : 0;
    cell->left = cell->top = cell->width = cell->height = cell->virtual_width = cell->virtual_height = cell->offset_x = cell->offset_y = 0;
    return cell;
}
XIIICell* create_cell(const Library& library) {
    const auto cell = guest::ptr<XIIICell>(allocate(sizeof(XIIICell)));
    return cell ? construct_cell(library, cell) : nullptr;
}
} // namespace hgn::base
