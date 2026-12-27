#include "ui/sprite.h"
#include "base/cell.h"
#include "base/debug.h"
#include "base/stream.h"
#include "ui/body.h"
#include "ui/cells.h"
#include "ui/media.h"
#include "ui/tables.h"
#include <algorithm>

namespace hgn::ui::sprite {
XIIISprite* construct(XIIISprite* s) {
    construct_animator(kProgram, s);
    use_table(s, tables::kSprite);
    const XIIILevel* const level = the_engine()->level.get();
    s->sounds = level ? level->sounds.value : 0;
    s->sequence.value = s->frame.value = s->body.value = s->member_of.value = s->movie.value = 0;
    s->default_frames_per_pulse = 1;
    s->sequence_counter = -1;
    s->duration_counter = 1;
    s->left = s->top = s->actual_left = s->actual_top = s->actual_width = s->actual_height = 0;
    s->motion_x = s->motion_y = s->motion_duration = s->motion_counter = 1;
    s->motion_delay = s->motion_delay_counter = 0;
    s->drag_x = s->drag_y = s->old_left = s->old_top = 0;
    s->old_next.value = s->receiver.value = s->old_cell.value = 0;
    s->moving = s->uses_input = s->dragging = s->mouse_inside = s->invisible = s->modal = s->default_input_result = false;
    s->transparency_check = s->uses_mouse = s->uses_keyboard = s->uses_joystick = s->redraw = true;
    Body* const body = create<Body, body::construct>();
    s->body.value = guest::to_guest(body);
    if (body) body->owner.value = guest::to_guest(s);
    return s;
}
void do_free(XIIISprite* s) {
    if (s->body) destroy(s->body);
    XIIIAnimator::Own::do_free(s);
}
void do_clear(XIIISprite* s) {
    if (s->body) s->body->clear();
    s->select_sequence(nullptr);
    XIIIAnimator::Own::do_clear(s);
}
void do_abort_reference_to(XIIISprite* s, XIIIObject* object) { forget(s->receiver, object) || forget(s->body, object) || forget(s->member_of, object) || forget(s->movie, object); }
void do_attach(XIIISprite* s, XIIINode* sequence) { if (!s->sequence) s->select_sequence(static_cast<Sequence*>(sequence)); }
void do_detach(XIIISprite* s, XIIINode* sequence) {
    if (s->sequence.get() != sequence) return;
    XIIINode* other = s->first.get();
    while (other && other == sequence) other = other->next.get();
    if (other) return s->select_sequence(static_cast<Sequence*>(other));
    s->sequence.value = s->frame.value = 0;
    s->redraw = true;
}
bool send_message(XIIISprite* s, int32_t message, XIIINode* receiver) {
    // The original never comes back when the receiver has parts and this one as well: it asks itself again for each of them.
    XIIINode* const to = receiver ? receiver : s;
    const auto* const target = object_cast<XIIISprite>(to);
    if (target && target->body && s->body)
        for (XIIINode* node = s->body->last.get(); node; node = node->previous.get()) if (XIIINode::Own::send_message(s, message, guest::ptr<XIIINode>(node->data))) return true;
    return XIIINode::Own::send_message(s, message, to);
}

// ---- files ---------------------------------------------------------------------------------------------
namespace {
bool read_index(XIIIStream* stream, int32_t* index) {
    port::Temporary<int32_t> value;
    const bool good = stream->read_integer(&*value);
    *index = *value;
    return good;
}
} // namespace
bool load_sequence(XIIISprite* s, XIIIStream* stream) {
    int32_t index;
    if (!read_index(stream, &index)) return false;
    if (index < 0) s->select_sequence(nullptr);
    return index < 0 || call<addr>(s, XIIISprite::kSelectSequence, s->at(index));
}
bool save_sequence(XIIISprite* s, XIIIStream* stream) { return stream->write_integer(uint32_t(s->index_of(s->sequence.get()))); }
bool load_frame(XIIISprite* s, XIIIStream* stream) {
    int32_t index;
    if (!read_index(stream, &index)) return false;
    if (index < 0) call(s, XIIISprite::kSelectFrame, 0);
    return index < 0 || (s->sequence && call<addr>(s, XIIISprite::kSelectFrame, s->sequence->at(index)));
}
bool save_frame(XIIISprite* s, XIIIStream* stream) {
    if (s->sequence) return stream->write_integer(uint32_t(s->sequence->index_of(s->frame.get())));
    return !s->frame && stream->write_integer(0xffffffff);
}
bool load_body(XIIISprite* s, XIIIStream* stream) {
    int32_t left;
    if (!s->body || !s->body->owner || !read_index(stream, &left)) return false;
    for (; left; --left) {
        XIIIObject* const part = load_object(kProgram, stream, nullptr);
        if (!part || !body::attach(s->body.get(), static_cast<XIIISprite*>(part))) return false;
    }
    return true;
}
bool save_body(XIIISprite* s, XIIIStream* stream) {
    if (!s->body || !s->body->owner) return false;
    int32_t left = s->body->count;
    if (!stream->write_integer(uint32_t(left))) return false;
    for (const XIIINode* node = s->body->first.get(); left; node = node->next.get(), --left) if (!node->data || !save_object(kProgram, guest::ptr<XIIIObject>(node->data), stream, 0)) return false;
    return true;
}
bool load_movie(XIIISprite* s, XIIIStream* stream) {
    call(s, XIIISprite::kSetMovie, 0);
    return load_named(stream, [s](const char* name) {
        const XIIILevel* const level = the_engine()->level.get();
        return level && level->movies && call<addr>(s, XIIISprite::kSetMovie, movie_list::add(level->movies.get(), name, false, true));
    });
}
bool save_movie(XIIISprite* s, XIIIStream* stream) { return save_named(stream, s->movie.get()); }
bool load_input(XIIISprite* s, XIIIStream* stream) {
    port::Temporary<bool> on;
    if (!stream->read_bool(&*on)) return false;
    call(s, XIIISprite::kSetInput, *on);
    return true;
}
bool save_input(XIIISprite* s, XIIIStream* stream) { return stream->write_byte(s->uses_input); }

// ---- sequences -----------------------------------------------------------------------------------------
Sequence* select_sequence(XIIISprite* s, Sequence* wanted) {
    s->redraw = true;
    const Sequence* const old = s->sequence.get();
    if (!wanted) {
        s->sequence.value = 0;
        call(s, XIIISprite::kSelectFrame, 0);
    } else if (s->animating && old && old->data != wanted->data) {
        if (old->data) old->sound()->stop();
        s->sequence.value = guest::to_guest(wanted);
        call(s, XIIISprite::kRewind, false);
        if (XIIIMediaNode* const sound = s->sequence->sound()) sound->play(s);
    } else {
        s->sequence.value = guest::to_guest(wanted);
        call(s, XIIISprite::kRewind, false);
    }
    return s->sequence.get();
}
void rewind(XIIISprite* s, bool to_first_sequence) {
    if (to_first_sequence) {
        if (s->first) s->select_sequence(static_cast<Sequence*>(s->first.get()));
    } else if (const Sequence* const sequence = s->sequence.get()) {
        s->sequence_counter = sequence->repeats;
        call(s, XIIISprite::kSelectFrame, sequence->first_frame());
    }
}
Frame* select_frame(XIIISprite* s, Frame* frame) {
    s->redraw = true;
    if (frame) s->duration_counter = int32_t(frame->duration);
    s->frame.value = guest::to_guest(frame);
    return frame;
}
void set_counters(XIIISprite* s, int32_t sequence, int32_t duration) {
    s->sequence_counter = std::max(sequence, -1);
    s->duration_counter = duration;
}
void set_default_frames_per_pulse(XIIISprite* s, uint32_t frames) { s->default_frames_per_pulse = frames ? frames : 1; }
Sequence* add_sequence(XIIISprite* s, int32_t frames_per_pulse, int32_t repeats) {
    XIIINode* const sequence = s->create_node();
    if (!sequence) return nullptr;
    call(sequence, Sequence::kSetFramesPerPulse, frames_per_pulse ? uint32_t(frames_per_pulse) : uint32_t(s->default_frames_per_pulse));
    call(sequence, Sequence::kSetRepeats, repeats);
    return static_cast<Sequence*>(s->append(sequence));
}
XIIIMediaNode* set_movie(XIIISprite* s, XIIIMediaNode* movie) { return static_cast<XIIIMediaNode*>(change_reference(s, s->movie, movie)); }
namespace {
MovieNode* movie_of(const XIIISprite* s) { return static_cast<MovieNode*>(s->movie.get()); }
} // namespace
XIIIMediaNode* open_movie(XIIISprite* s, const char* file, const Color* background, bool stretch, bool destroy_old) {
    const XIIILevel* const level = the_engine()->level.get();
    if (!level) return nullptr;
    if (s->movie) {
        if (movie_of(s)->picture) destroy_object(movie_of(s)->picture.get());
        if (destroy_old) destroy_object(s->movie.get());
        call(s, XIIISprite::kSetMovie, 0);
    }
    if (!call<addr>(s, XIIISprite::kSetMovie, movie_list::add(level->movies.get(), file, stretch, true))) return nullptr;
    if (!movie_of(s)->picture) {
        if (!s->movie->is_referenced()) destroy_object(s->movie.get());
        call(s, XIIISprite::kSetMovie, 0);
        return nullptr;
    }
    s->clear();
    XIIIGraphicNode* const picture = movie_of(s)->picture.get();
    if (Sequence* const only = add_sequence(s, int32_t(movie::frames_per_pulse(movie_of(s))), -1)) sequence::add_graphic(only, picture, 0, 0, 1);
    if (background->red || background->green || background->blue) movie_of(s)->picture->fill_with(background);
    call(s, XIIISprite::kRewind, true);
    return movie_of(s);
}
XIIIMediaNode* play_movie(XIIISprite* s, const char* file, const Color* background, bool stretch, bool destroy_old) {
    if (!open_movie(s, file, background, stretch, destroy_old)) return nullptr;
    s->start_animation();
    movie_of(s)->play(s);
    return movie_of(s);
}

// ---- place ---------------------------------------------------------------------------------------------
void set_location(XIIISprite* s, int32_t left, int32_t top) {
    const int32_t x = left - s->left, y = top - s->top;
    if (s->body && (x || y)) for_each_part(s, [&](XIIISprite* part) { part->set_location(part->left + x, part->top + y); });
    if (left == s->left && top == s->top) return;
    s->redraw = true;
    s->left = left;
    s->top = top;
}
void get_maximum_size(XIIISprite* s, int32_t* width, int32_t* height) {
    if (s->sequence) call(s->sequence.get(), Sequence::kGetMaximumSize, width, height);
    else *height = *width = 0;
}
void get_maximum_bounds(XIIISprite* s, int32_t* left, int32_t* top, int32_t* width, int32_t* height, bool with_body, bool all_sequences) {
    const auto add = [&](XIIINode* sequence) { call(sequence, Sequence::kGetMaximumBounds, left, top, width, height); };
    if (all_sequences) for (XIIINode* sequence = s->first.get(); sequence; sequence = sequence->next.get()) add(sequence);
    else if (s->sequence) add(s->sequence.get());
    if (with_body) for_each_part(s, [&](XIIISprite* part) { call(part, XIIISprite::kGetMaximumBounds, left, top, width, height, true, all_sequences); });
}
void set_actual_bounds(XIIISprite* s, int32_t left, int32_t top, int32_t width, int32_t height) {
    s->actual_left = left;
    s->actual_top = top;
    s->actual_width = width;
    s->actual_height = height;
    call(s, XIIISprite::kSetInput, bool(s->uses_input)); // moves the region
    s->redraw = false;
}
int32_t x_on_screen(const XIIISprite* s, int32_t x) { return s->cell()->left - s->cell()->offset_x + x; }
int32_t y_on_screen(const XIIISprite* s, int32_t y) { return s->cell()->top - s->cell()->offset_y + y; }
int32_t x_in_cell(XIIISprite* s, int32_t x) { return s->cell()->offset_x - s->cell()->left + x; }
int32_t y_in_cell(XIIISprite* s, int32_t y) { return s->cell()->offset_y - s->cell()->top + y; }
void change_cell(XIIISprite* s, XIIICell* cell) {
    XIIICell* const old = s->cell();
    if (!cell || !old) return;
    const int32_t x = x_on_screen(s, s->left), y = y_on_screen(s, s->top);
    old->end_reference_to(s);
    old->remove(s);
    cell->append(s);
    for_each_part(s, [cell](XIIISprite* part) { change_cell(part, cell); });
    s->set_location(x_in_cell(s, x), y_in_cell(s, y));
}
namespace {
void order_body(XIIISprite* s) { // each part directly behind the one before
    XIIISprite* previous = s;
    for_each_part(s, [&](XIIISprite* part) {
        call(part, XIIINode::kMoveAfter, previous);
        previous = part;
    });
}
XIIIModalCell* modal_cell(const XIIISprite* s) { return s->modal ? object_cast<XIIIModalCell>(s->cell()) : nullptr; }
} // namespace
XIIINode* move_before(XIIISprite* s, XIIINode* marker) {
    if (!XIIINode::Own::move_before(s, marker)) return nullptr;
    order_body(s);
    return marker;
}
XIIINode* move_after(XIIISprite* s, XIIINode* marker) {
    if (!XIIINode::Own::move_after(s, marker)) return nullptr;
    order_body(s);
    return marker;
}
void move_to_first(XIIISprite* s) {
    if (!s->list) return;
    if (XIIINode* const first = s->list->first.get(); first != s) {
        call(s, XIIINode::kMoveBefore, first);
        order_body(s);
    }
    if (XIIIModalCell* const cell = modal_cell(s)) cell->shade->prevent_animation();
}
void move_to_last(XIIISprite* s) {
    if (!s->list) return;
    if (XIIIModalCell* const cell = modal_cell(s)) {
        call(cell, XIIINode::kMoveToLast);
        call(cell->shade.get(), XIIINode::kMoveToFirst);
        cell->shade->force_animation();
    }
    XIIINode* const last = s->list->last.get();
    if (last == s) return;
    call(s, XIIINode::kMoveAfter, last);
    for_each_part(s, [](XIIISprite* part) { call(part, XIIINode::kMoveToLast); });
}

// ---- input ---------------------------------------------------------------------------------------------
bool can_use_input(XIIISprite* s) {
    const XIIICell* const cell = s->cell();
    if (!s->uses_input || !s->data || !s->animating || !the_engine()->animating || !cell || !cell->animating) return false;
    const auto* const level = static_cast<const XIIILevel*>(cell->list.get());
    return level && level->animating;
}
bool set_uses_input(XIIISprite* s, bool on) {
    if (on != s->uses_input) s->redraw = true;
    s->uses_input = on;
    if (on && !s->data) call(s, XIIINode::kUnload); // creates the region
    else if (on && s->list) platform::move_region(s->data, x_on_screen(s, s->actual_left), y_on_screen(s, s->actual_top), s->actual_width, s->actual_height);
    return s->uses_input;
}
void create_region(XIIISprite* s) {
    s->do_unload();
    const int32_t w = std::max<int32_t>(s->actual_width, 1), h = std::max<int32_t>(s->actual_height, 1);
    s->set_data(s->list ? platform::create_region(s, x_on_screen(s, s->actual_left), y_on_screen(s, s->actual_top), w, h) : platform::create_region(s, 0, 0, 1, 1));
}
void destroy_region(XIIISprite* s) {
    if (!s->data) return;
    call(s, XIIISprite::kSetInput, false);
    platform::destroy_region(s->data);
    s->set_data(0);
}
bool is_transparent(XIIISprite* s, int32_t x, int32_t y) {
    const XIIIGraphicNode* const graphic = s->frame ? s->frame->graphic() : nullptr;
    if (!graphic) return false;
    const platform::ColorKey& key = graphic->blit.keys.source;
    if (key.mode == platform::ColorKey::None) return false;
    const uint32_t color = graphic->pixel_at(x - s->actual_left, y - s->actual_top), first = platform::convert_rgb(&key.first);
    return key.mode == platform::ColorKey::One ? color == first : color >= first && color <= platform::convert_rgb(&key.last);
}
bool find_mouse(XIIISprite* s, int32_t x, int32_t y) {
    const XIIICell* const cell = s->cell();
    const int32_t in_cell_x = x_on_screen(s, x) - cell->left, in_cell_y = y_on_screen(s, y) - cell->top;
    const XIIIGraphicNode* const graphic = s->frame ? s->frame->graphic() : nullptr;
    bool inside = in_cell_x >= 0 && in_cell_y >= 0 && in_cell_x < cell->width && in_cell_y < cell->height;
    if (inside && s->transparency_check) inside = !is_transparent(s, x, y);
    else if (inside) {
        const int32_t in_frame_x = x - s->actual_left, in_frame_y = y - s->actual_top;
        inside = graphic && in_frame_x >= 0 && in_frame_x < graphic->width && in_frame_y >= 0 && in_frame_y < graphic->height;
    }
    return s->mouse_inside = inside;
}
bool default_input_result(XIIISprite* s, Input*) { return s->default_input_result; }

// ---- drag and drop -------------------------------------------------------------------------------------
void drag(XIIISprite* s, int32_t x, int32_t y) {
    s->drag_x = x_in_cell(s, x) - s->left;
    s->drag_y = y_in_cell(s, y) - s->top;
    if (!call<bool>(s, XIIISprite::kSetDragging, call<bool>(s, XIIISprite::kCanDrag, x, y))) return;
    call(s, XIIISprite::kDoDrag);
    call(s, XIIISprite::kAfterDrag);
    call(s, XIIISprite::kOnDrag);
}
void do_drag(XIIISprite* s) {
    s->old_left = s->left;
    s->old_top = s->top;
    s->old_next.value = s->next.value;
    s->old_cell.value = s->list.value;
    XIIICell* const cell = create_cell(kProgram);
    s->list->list->append(cell);
    const XIIIEngine* const engine = the_engine();
    call(cell, XIIICell::kSetBounds, 0, 0, int32_t(engine->screen_width), int32_t(engine->screen_height));
    change_cell(s, cell);
    cell->start_animation();
}
void drop(XIIISprite* s) {
    if (!s->dragging) return;
    auto* const receiver = call<XIIISprite*>(s, XIIISprite::kFindReceiver);
    call(s, XIIISprite::kSetDragging, false);
    if (!receiver) {
        call(s, XIIISprite::kDoAbortDrop);
        call(s, XIIISprite::kOnAbortDrop);
        return;
    }
    call(s, XIIISprite::kDoDrop, receiver);
    call(s, XIIISprite::kAfterDrop);
    call(s, XIIISprite::kOnDrop);
    call(receiver, XIIISprite::kDoReceive, s);
    call(receiver, XIIISprite::kOnReceive, s);
    s->old_cell.value = 0;
}
void do_abort_drop(XIIISprite* s) {
    XIIICell* const cell = s->cell();
    change_cell(s, s->old_cell.get());
    s->old_cell.value = 0;
    the_engine()->retire(cell);
    if (s->old_next) {
        call(s, XIIINode::kMoveAfter, s->old_next.get());
        s->old_next.value = 0;
    }
    s->set_location(s->old_left, s->old_top);
}
void do_drop(XIIISprite* s, XIIISprite* receiver) {
    XIIICell* const cell = s->cell();
    const auto* const viewer = object_cast<XIIIViewer>(receiver);
    change_cell(s, viewer ? viewer->inside.get() : receiver->cell());
    the_engine()->retire(cell);
    s->old_next.value = 0;
}
XIIISprite* find_receiver(XIIISprite* s) { return s->receiver.get(); }
bool set_dragging(XIIISprite* s, bool on) { return s->dragging = on; }

// ---- animation -----------------------------------------------------------------------------------------
bool can_select_frame(XIIISprite* s) {
    if (!s->sequence) return false;
    const XIIIEngine* const engine = the_engine();
    const uint32_t step = engine->frames_per_pulse / s->sequence->frames_per_pulse;
    return step && s->frame_counter % step == 0;     // a sequence that is faster than the engine crashes the original
}
void do_prepare_frame(XIIISprite* s) {
    move(s);
    if (!s->dragging) return;
    const Point mouse = cursor_position();
    s->set_location(x_in_cell(s, mouse.x - s->drag_x), y_in_cell(s, mouse.y - s->drag_y));
    call(s, XIIISprite::kDoDragging, mouse.x, mouse.y);
    call(s, XIIISprite::kOnDragging, mouse.x, mouse.y);
}
void do_animate_frame(XIIISprite* s) {
    if (XIIISprite::pass == XIIISprite::Pass::Advance) return;
    const Frame* const frame = s->frame.get();
    XIIIGraphicNode* const graphic = frame ? frame->graphic() : nullptr;
    if (!graphic) return;
    const int32_t left = s->left + frame->left, top = s->top + frame->top;
    if (s->redraw) call(s, XIIISprite::kSetActualBounds, graphic->blit.left + left, graphic->blit.top + top, int32_t(graphic->width), int32_t(graphic->height));
    if (!s->invisible && !(extras.hides && extras.hides(s))) {
        const Point shift = extras.shift ? extras.shift(s) : Point{};
        graphic->render_to(s->cell()->data, left + shift.x - s->cell()->offset_x, top + shift.y - s->cell()->offset_y);
        if (extras.drawn) extras.drawn(s, x_on_screen(s, graphic->blit.left + left + shift.x), y_on_screen(s, graphic->blit.top + top + shift.y));
    }
    platform::order_region(s->data);
}
void do_next_frame(XIIISprite* s) {
    moved(s);
    if (--s->duration_counter) return;
    if (s->frame) call(s, XIIISprite::kSelectFrame, s->frame->next.get());
    if (s->frame) return;
    if (s->sequence_counter >= 0 && --s->sequence_counter < 1) return s->stop_animation();
    call(s, XIIISprite::kSelectFrame, s->sequence->first.get());
}
bool can_start(XIIISprite* s) {
    if (!s->list) debug("XIIISprite::CanStartAnimation() The sprite is not appended to a cell (Sprite={})\n", name_of(s));
    else if (s->sequence) {
        if (s->sequence->repeats) return true;
        const std::string sequence = name_of(s->sequence.get()); // first: the classes remember their names in this order
        debug("XIIISprite::CanStartAnimation() No repeat behaviour set (Sprite={}, SequenceList={})\n", name_of(s), sequence);
    } else if (s->first) debug("XIIISprite::CanStartAnimation() No sequence list set (Sprite={})\n", name_of(s));
    return false;
}
void do_start(XIIISprite* s) {
    call(s, XIIISprite::kRewind, false);
    call(the_engine(), XIIIEngine::kSetFramesPerPulse, uint32_t(s->sequence->frames_per_pulse));
}
void after_start(XIIISprite* s) {
    for_body<&XIIIAnimator::start_animation>(s);
    if (s->sequence && s->sequence->data) s->sequence->sound()->play(s);
}
bool can_stop(XIIISprite* s) { return bool(s->sequence); }
void do_stop(XIIISprite* s) {
    if (s->sequence && s->sequence->data) s->sequence->sound()->stop();
    for_body<&XIIIAnimator::stop_animation>(s);
}

// ---- motion --------------------------------------------------------------------------------------------
void move(XIIISprite* s) {
    if (!s->moving || s->motion_delay_counter) return;
    call(s, XIIISprite::kDoMove);
    call(s, XIIISprite::kOnMove);
}
void moved(XIIISprite* s) {
    if (!s->moving) return;
    if (s->motion_delay_counter) --s->motion_delay_counter;
    else call(s, XIIISprite::kDoMoved);
}
void start_motion(XIIISprite* s) {
    s->motion_counter = s->motion_duration;
    s->moving = s->motion_duration != 0;
    s->motion_delay_counter = s->motion_delay;
    call(s, XIIISprite::kDoStartMotion);
    call(s, XIIISprite::kOnStartMotion);
}
void stop_motion(XIIISprite* s) {
    if (!s->moving) return;
    s->moving = false;
    call(s, XIIISprite::kDoStopMotion);
    call(s, XIIISprite::kOnStopMotion);
}
void do_move(XIIISprite* s) { s->set_location(s->left + s->motion_x, s->top + s->motion_y); }
void do_moved(XIIISprite* s) { if (s->motion_counter > 0 && !--s->motion_counter) stop_motion(s); } // less than 0: without end
void set_motion(XIIISprite* s, int32_t x, int32_t y) {
    s->motion_x = x;
    s->motion_y = y;
}
void set_motion_duration(XIIISprite* s, int32_t duration) { s->motion_duration = s->motion_counter = duration; }
void set_motion_delay(XIIISprite* s, int32_t delay) { s->motion_delay = s->motion_delay_counter = delay; }
} // namespace hgn::ui::sprite
