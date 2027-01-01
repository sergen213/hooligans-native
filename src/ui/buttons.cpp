#include "ui/buttons.h"
#include "ui/body.h"
#include "ui/complex_control.h"
#include "ui/scroll_bar.h"
#include "ui/tables.h"

namespace hgn::ui {
ButtonFiles standard_files(uint32_t first) {
    const Ptr<char>* const names = the_engine()->picture_names + first;
    return {names[0].get(), names[1].get(), names[2].get(), names[3].get()};
}

namespace button {
XIIIButton* construct(XIIIButton* b) {
    control::construct(b);
    use_table(b, tables::kButton);
    b->down.value = b->up.value = b->hilited.value = b->dimmed.value = b->click_sound.value = b->hilite_sound.value = 0;
    b->click_delay = b->width = b->height = 0;
    b->click_sound_plays = b->hilite_sound_played = b->pressed = false;
    b->with_sound = true;
    return b;
}
void do_clear(XIIIButton* b) {
    for (const uint32_t slot : {XIIIButton::kSetUp, XIIIButton::kSetHilited, XIIIButton::kSetDimmed, XIIIButton::kSetDown, XIIIButton::kSetClickSound, XIIIButton::kSetHiliteSound}) call(b, slot, 0);
    b->click_delay = b->width = b->height = 0;
    b->click_sound_plays = b->hilite_sound_played = b->pressed = false;
    control::do_clear(b);
}
void do_abort_reference_to(XIIIButton* b, XIIIObject* object) {
    control::do_abort_reference_to(b, object);
    forget(b->up, object);
    forget(b->hilited, object);
    forget(b->dimmed, object);
    forget(b->down, object);
    forget(b->click_sound, object);
    forget(b->hilite_sound, object);
}

// ---- making it ready -----------------------------------------------------------------------------------
namespace {
constexpr int32_t kFramesPerPulse = 6;
void add_state(XIIIButton* b, uint32_t slot, const char* file) {
    if (file) sequence::add_file(call<Sequence*>(b, slot, sprite::add_sequence(b, kFramesPerPulse, -1)), file, 1);
    else call(b, slot, 0);
}
void add_sound(XIIIButton* b, uint32_t slot, const char* file, uint32_t standard) {
    const XIIIEngine* const engine = the_engine();
    if (!file) file = engine->picture_names[standard].get();
    call(b, slot, file ? engine->level->sounds->add_loaded(file) : nullptr);
}
} // namespace
Sequence* add_picture(XIIIButton* b, const char* file) {
    if (!file) return nullptr;
    Sequence* const added = sprite::add_sequence(b, kFramesPerPulse, -1);
    sequence::add_file(added, file, 1);
    return added;
}
void begin(XIIIButton* b, int32_t* step) {
    b->begin_population(step);
}
void add_up(XIIIButton* b, const char* file) { add_state(b, XIIIButton::kSetUp, file); }
void add_states(XIIIButton* b, const char* hilited, const char* dimmed, const char* down) {
    add_state(b, XIIIButton::kSetHilited, hilited);
    add_state(b, XIIIButton::kSetDimmed, dimmed);
    add_state(b, XIIIButton::kSetDown, down);
}
void add_sounds(XIIIButton* b, const char* click_sound, const char* hilite_sound) {
    add_sound(b, XIIIButton::kSetClickSound, click_sound, 72);
    add_sound(b, XIIIButton::kSetHiliteSound, hilite_sound, 73);
}
void finish(XIIIButton* b, int32_t* step, int32_t left, int32_t top, bool enabled) {
    b->set_location(left, top);
    call(b, XIIISprite::kSetInput, true);
    b->hilite_sound_played = b->click_sound_plays = false;
    b->populate_nodes(step);
    *step = 0; // Buttons report the unknown step here, not the usual pre-activation step 5.
    if (enabled) control::enable(b);
    else {
        control::disable(b);
        show_state_now(b);
    }
    b->activate_nodes(step);
}
void set_up(XIIIButton* b, int32_t left, int32_t top, bool enabled, const char* up, const char* hilited, const char* dimmed, const char* down, const char* click_sound, const char* hilite_sound) {
    ListPopulation population(b);
    begin(b, &population.step);
    add_up(b, up);
    add_states(b, hilited, dimmed, down);
    add_sounds(b, click_sound, hilite_sound);
    finish(b, &population.step, left, top, enabled);
}
void set_up_empty(XIIIButton* b, int32_t left, int32_t top, int32_t width, int32_t height, bool enabled, const char* hilited, const char* dimmed, const char* down, const char* click_sound, const char* hilite_sound) {
    ListPopulation population(b);
    begin(b, &population.step);
    b->width = width;
    b->height = height;
    if (width && height) sequence::add_empty(call<Sequence*>(b, XIIIButton::kSetUp, sprite::add_sequence(b, kFramesPerPulse, -1)), width, height, 1);
    else add_up(b, nullptr);
    add_states(b, hilited, dimmed, down);
    add_sounds(b, click_sound, hilite_sound);
    finish(b, &population.step, left, top, enabled);
}

// ---- what it looks like --------------------------------------------------------------------------------
namespace {
void show(XIIIButton* b, const Ptr<Sequence>& wanted) { // or the normal picture when there is none
    Sequence* const sequence = wanted ? wanted.get() : b->up.get();
    if (sequence && b->sequence.get() != sequence) b->select_sequence(sequence);
}
} // namespace
void show_state(XIIIButton* b, int32_t mouse_x, int32_t mouse_y) {
    if (!b->enabled) return show(b, b->dimmed);
    if (b->pressed || b->dragging) return show(b, b->down);
    const int32_t left = sprite::x_on_screen(b, b->actual_left), top = sprite::y_on_screen(b, b->actual_top);
    const bool over = left <= mouse_x && mouse_x < left + b->actual_width && top <= mouse_y && mouse_y < top + b->actual_height
        && sprite::find_mouse(b, sprite::x_in_cell(b, mouse_x), sprite::y_in_cell(b, mouse_y));
    show(b, over ? b->hilited : b->up);
}
void show_state_now(XIIIButton* b) {
    const Point mouse = cursor_position();
    call(b, XIIIButton::kShowState, mouse.x, mouse.y);
}
void set_pressed(XIIIButton* b, bool pressed) {
    b->click_delay = 0;
    b->pressed = pressed;
}
void do_force(XIIIButton* b) {
    sprite::for_body<&XIIIAnimator::force_animation>(b);
    show_state_now(b);
}
void do_abort_drop(XIIIButton* b) {
    sprite::do_abort_drop(b);
    show_state_now(b);
}
void do_drop(XIIIButton* b, XIIISprite* receiver) {
    sprite::do_drop(b, receiver);
    show_state_now(b);
}
void do_disable(XIIIButton* b) {
    if (!b->click_sound_plays || !b->click_sound->is_playing()) show_state_now(b);
    if (b->hilite_sound) b->hilite_sound->stop();
    b->hilite_sound_played = false;
}

// ---- being executed ------------------------------------------------------------------------------------
namespace {
void execute_silently(XIIIButton* b) {
    b->with_sound = false;
    control::accept(b);
    control::execute(b);
    b->with_sound = true;
}
void play_click(XIIIButton* b) {
    b->click_sound->play(b);
    b->click_sound_plays = true;
    show(b, b->down);
}
void press_for_a_moment(XIIIButton* b) {
    call(b, XIIIButton::kSetPressed, true);
    show(b, b->down);
    b->click_delay = 2;
}
void take_focus(XIIIButton* b) { if (b->can_focus && !b->focused) control::focus(b); }
} // namespace
void do_select_frame(XIIIButton* b) {
    if (!b->click_delay || --b->click_delay) return;
    call(b, XIIIButton::kSetPressed, false);
    take_focus(b);
    execute_silently(b);
}
bool do_validate(XIIIButton* b) { return !b->click_sound_plays && !b->click_delay; }
void before_execute(XIIIButton* b) {
    if (!b->with_sound) return;
    if (b->hilite_sound) b->hilite_sound->stop();
    if (b->click_sound) {
        if (b->click_sound_plays) { b->click_sound->stop(); return; }
        take_focus(b);
        play_click(b);
    } else if (!b->click_delay) {
        take_focus(b);
        press_for_a_moment(b);
    }
}
void after_execute(XIIIButton* b) {
    control::after_execute(b);
    show_state_now(b);
}
void do_stop_sound(XIIIButton* b, XIIIMediaNode* sound) {
    if (b->click_sound_plays && sound == b->click_sound.get()) {
        b->click_sound_plays = false;
        execute_silently(b);
        if (b->enabled) show_state_now(b);
    } else if (sound == b->hilite_sound.get()) show_state_now(b);
}

// ---- input ---------------------------------------------------------------------------------------------
bool do_key_down(XIIIButton* b, Input* input) {
    const bool done = control::do_key_down(b, input);
    if (b->hilite_sound) b->hilite_sound->stop();
    const bool is_shortcut = input->key == b->shortcut_key && input->flags == b->shortcut_modifiers;
    if (b->click_sound_plays) {
        if (!is_shortcut) b->click_sound->stop();
        return true;
    }
    if (b->click_delay && is_shortcut) return true;
    const bool plain = !(input->flags & key::kModifiers);
    const bool enter = (b->focused || b->dialog_role == XIIIControl::kAcceptsDialog) && input->key == key::kEnter && plain;
    const bool escape = b->dialog_role == XIIIControl::kRejectsDialog && input->key == key::kEscape && plain;
    if (!enter && !escape) return done;
    if (b->click_sound) play_click(b);
    else if (b->click_delay) execute_silently(b);
    else press_for_a_moment(b);
    return true;
}
bool do_mouse_click(XIIIButton* b, Input* input) {
    const bool done = control::do_mouse_click(b, input);
    if (b->hilite_sound) b->hilite_sound->stop();
    if (b->click_sound_plays) {
        b->click_sound->stop();
        return true;
    }
    if (!b->mouse_inside || !b->enabled) return done;
    if (b->click_sound) play_click(b);
    else execute_silently(b);
    return true;
}
bool do_mouse_double_click(XIIIButton* b, Input* input) {
    const bool done = control::do_mouse_double_click(b, input);
    call(b, XIIIButton::kSetPressed, false);
    call(b, XIIIButton::kShowState, int32_t(input->x), int32_t(input->y));
    return done;
}
bool do_mouse_down(XIIIButton* b, Input* input) {
    const bool done = control::do_mouse_down(b, input);
    if (!b->enabled || !b->mouse_inside) return done;
    call(b, XIIIButton::kSetPressed, true);
    show(b, b->down);
    return true;
}
bool do_mouse_up(XIIIButton* b, Input* input) {
    const bool done = control::do_mouse_up(b, input);
    if (!b->pressed) return done;
    call(b, XIIIButton::kSetPressed, false);
    return true;
}
bool do_mouse_move(XIIIButton* b, Input* input) {
    const bool done = control::do_mouse_move(b, input);
    if (b->click_sound_plays) return true;
    if (!b->enabled) return done;
    if (!b->mouse_inside) return call<bool>(b, XIIISprite::kOnMouseLeave, input) || done;
    if (!b->hilite_sound_played && b->hilite_sound && !b->hilite_sound->is_playing()) {
        b->hilite_sound_played = true;
        b->hilite_sound->play(b);
    }
    show(b, b->pressed || b->dragging ? b->down : b->hilited);
    return true;
}
bool do_mouse_leave(XIIIButton* b, Input* input) {
    if (b->hilite_sound) {
        b->hilite_sound_played = false;
        b->hilite_sound->stop();
    }
    if (!b->click_sound_plays) {
        call(b, XIIIButton::kSetPressed, false);
        if (b->enabled) show(b, b->dragging ? b->down : b->up);
    }
    control::do_mouse_leave(b, input);
    return true;
}
} // namespace button

namespace check_button {
CheckButton* construct(CheckButton* b) {
    button::construct(b);
    use_table(b, tables::kCheckButton);
    b->off = b->on = {};
    b->checked = false;
    b->label_side = XIIIControl::kRight;
    control::set_usual_bevel(b);
    return b;
}
void do_clear(CheckButton* b) {
    b->off = b->on = {};
    b->checked = false;
    button::do_clear(b);
}
void set_up(CheckButton* b, int32_t left, int32_t top, bool checked, bool enabled, const char* up, const char* checked_up, const char* hilited, const char* checked_hilited, const char* dimmed, const char* checked_dimmed,
    const char* down, const char* checked_down, const char* click_sound, const char* hilite_sound) {
    const auto add = [b](Ptr<Sequence>* member, const char* file) { member->value = guest::to_guest(button::add_picture(b, file)); };
    ListPopulation population(b);
    button::begin(b, &population.step);
    button::add_up(b, up);
    add(&b->on.up, checked_up);
    button::add_states(b, hilited, dimmed, down);
    add(&b->on.hilited, checked_hilited);
    add(&b->on.dimmed, checked_dimmed);
    add(&b->on.down, checked_down);
    button::add_sounds(b, click_sound, hilite_sound);
    b->off.up = b->up;
    b->off.dimmed = b->dimmed;
    b->off.hilited = b->hilited;
    b->off.down = b->down;
    call<bool>(b, CheckButton::kSetChecked, checked);
    button::finish(b, &population.step, left, top, enabled);
}
bool set_checked(CheckButton* b, bool checked) {
    b->checked = checked;
    const auto set = [b](uint32_t slot, const Ptr<Sequence>& picture) { if (picture) call(b, slot, picture.get()); };
    const CheckButton::Pictures& pictures = checked ? b->on : b->off;
    set(XIIIButton::kSetUp, pictures.up);
    set(XIIIButton::kSetHilited, pictures.hilited);
    set(XIIIButton::kSetDimmed, pictures.dimmed);
    set(XIIIButton::kSetDown, pictures.down);
    button::show_state_now(b);
    return b->checked;
}
namespace {
void change_to(CheckButton* b, bool checked) {
    if (b->checked == checked) return;
    call<bool>(b, CheckButton::kSetChecked, checked);
    call(b, checked ? CheckButton::kDoCheck : CheckButton::kDoUncheck);
    call(b, checked ? CheckButton::kOnCheck : CheckButton::kOnUncheck);
    control::change(b);
    call(b, XIIIControl::kOnChange);
}
} // namespace
void check(CheckButton* b) { change_to(b, true); }
void uncheck(CheckButton* b) { change_to(b, false); }
void do_execute(CheckButton* b) { change_to(b, !b->checked); }
} // namespace check_button

namespace home_button {
HomeButton* construct(HomeButton* b) {
    check_button::construct(b);
    use_table(b, tables::kHomeButton);
    b->scroll_bar.value = 0;
    return b;
}
void do_abort_reference_to(HomeButton* b, XIIIObject* object) {
    button::do_abort_reference_to(b, object);
    forget(b->scroll_bar, object);
}
void do_populate(HomeButton* b) { if (b->scroll_bar && b->scroll_bar->scrolled) body::attach(b->scroll_bar->scrolled->body.get(), b); }
void do_check(HomeButton* b) { if (b->scroll_bar) scroll_bar::set_location(b->scroll_bar.get(), 0); }
void do_uncheck(HomeButton* b) { if (b->scroll_bar) scroll_bar::set_location(b->scroll_bar.get(), b->scroll_bar->maximum); }
bool do_mouse_down(HomeButton* b, Input* input) {
    const bool done = button::do_mouse_down(b, input);
    if (!b->enabled || !b->mouse_inside) return done;
    if (XIIIControl* const scrolled = b->scroll_bar->scrolled.get(); scrolled && !scrolled->focused) control::focus(scrolled);
    return true;
}
} // namespace home_button

namespace loader_button {
XIIIButton* construct(XIIIButton* b) {
    button::construct(b);
    use_table(b, tables::kLoaderButton);
    return b;
}
void do_execute(XIIIButton*) {
    the_engine()->hide_cursor();
    call(the_engine(), XIIIEngine::kSetPostPopulate, true);
}
} // namespace loader_button

namespace refresh_button {
XIIIButton* construct(XIIIButton* b) {
    button::construct(b);
    use_table(b, tables::kRefreshButton);
    return b;
}
void set_up(XIIIButton* b, int32_t left, int32_t top) {
    if (!the_engine()) return;
    const ButtonFiles files = standard_files(60);
    button::set_up(b, left, top, true, files.up, files.hilited, files.dimmed, files.down, nullptr, nullptr);
}
void do_execute(XIIIButton* b) {
    auto* const owner = b->member_of ? object_cast<XIIIComplexControl>(b->member_of->owner.get()) : nullptr;
    if (!owner) return;
    control::focus(owner);
    complex_control::refresh(owner);
}
} // namespace refresh_button
} // namespace hgn::ui
