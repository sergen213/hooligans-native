#include "base/engine.h"
#include "base/control.h"
#include "base/debug.h"
#include "base/media.h"
#include "base/random.h"
#include "base/schema.h"
#include <array>

namespace hgn::base {
namespace {
constexpr auto kThiscall = port::Convention::Thiscall;
// Places of the program: variables, and functions that the platform layer calls.
constexpr addr kTheEngine = 0x546b18, kTimerDuration = 0x546b1c, kApplicationData = 0x53583c, kProgramTitle = 0x53c05c, kBuildName = 0x535850;
constexpr addr kEventFunctions[] = {0x450f30, 0x450f50, 0x450f70, 0x450f90, 0x450fb0, 0x450fd0, 0x450ff0, 0x451010, 0x451030, 0x451050, 0x451070, 0x451090, 0x4510b0};
constexpr addr kTimerFunction = 0x4510d0, kCanTerminateFunction = 0x451100, kStoreFunction = 0x451110, kRestoreFunction = 0x451130;
struct ApplicationData { addr title, can_terminate, build, store_memory, restore_memory; };

// UI callbacks registered by the module above the engine.
constexpr port::Original<XIIINode*(XIIIList* fonts, const char*, int32_t height, int32_t width, int32_t gap, int32_t characters_in_row)> kAddFont{"hooligans", 0x465ed0, kThiscall};
constexpr port::Original<void(XIIINode* font, int32_t width, int32_t character, int32_t)> kSetWidth{"hooligans", 0x465af0, kThiscall};
constexpr port::Original<void(XIIIList* joysticks)> kFindJoysticks{"hooligans", 0x46e5a0, kThiscall};
constexpr uint32_t kSelectCursor = 56;            // of XIIIMouseNode: makes it the cursor of the platform layer

XIIIList* create_list(uint32_t size, addr constructor) {
    const addr list = allocate(size);
    return list ? port::Original<XIIIList*(addr)>{"hooligans", constructor, kThiscall}(list) : nullptr;
}
template <class T> void destroy(port::Ptr<T>* object) {
    destroy_object(object->get());
    object->value = 0;
}
void log_level(const char* what, XIIILevel* level) { debug("XIIIEngine::Select() {} level... (Level={})\n", what, name_of(level)); }

// Width of the letters of the system font, from 0x20 on. The original forgot 0xa0.
constexpr int8_t kLetterWidths[] = {
    -1, 3, 3, 3, 2, 3, 3, 3, 3, 3, 3, 6, 12, 8, 12, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 7, 7, 4, 6, 4, 3,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 2, 15,
    2, 6, 3, 6, 3, 6, 3, 6, 3, 3, 3, 3, 3, 6, 6, 6, 6, 6, 6, 6, 4, 6, 6, 6, 6, 6, 6, 3, 3, 3, 3, 4,
    4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 3, 3, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
    -1, 3, 6, 3, 3, 3, 3, 3, 3, 3, 3, 8, 7, 8, 3, 0, 3, 5, 3, 3, 2, 7, 3, 8, 12, 3, 3, 8, 3, 3, 3, 3,
    0, 0, 0, 0, 1, 0, 3, 3, 0, 0, 0, 1, 0, 0, 0, 1, 3, 0, 0, 0, 0, 0, 1, 6, 3, 0, 0, 0, 1, 0, 3, 3,
    2, 2, 2, 3, 4, 1, 6, 6, 2, 2, 2, 4, 3, 3, 3, 4, 3, 3, 2, 2, 2, 3, 4, 6, 6, 2, 2, 2, 4, 2, 3, 4,
};
static_assert(std::size(kLetterWidths) == 0x100 - 0x20);
} // namespace

XIIIEngine* the_engine() { return guest::ptr<XIIIEngine>(guest::ref<addr>(kProgram.at(kTheEngine))); }

// ---- levels --------------------------------------------------------------------------------------------
XIIILevel* XIIIEngine::Own::select_level(XIIIEngine* engine, XIIILevel* level) {
    if (!level || level == engine->level.get()) return nullptr;
    engine->flags |= kSelecting;
    platform::stop_input();
    engine->next_level.value = guest::to_guest(level);
    return level;
}
void XIIIEngine::Own::select(XIIIEngine* engine) {
    const auto call = [&](uint32_t slot) { port::virtual_call<void>(engine->level.get(), slot); };
    const auto media = [&](void (*function)(XIIIList*)) { function(engine->level->sounds.get()); function(engine->level->movies.get()); };
    engine->pause_animation();
    if (engine->level) {
        port::Temporary<int32_t> mode;
        *mode = engine->level->leave_mode;
        if (!port::virtual_call<bool>(engine->level.get(), XIIILevel::kCanLeave, &*mode)) {
            engine->next_level.value = 0;
            engine->resume_animation();
            engine->flags &= ~kSelecting;
            return;
        }
        engine->debug_system();
        switch (*mode) {
        case XIIILevel::kDestroy:
            log_level("Destroying", engine->level.get());
            call(XIIILevel::kOnDestroy);
            media(MediaList::stop);
            destroy_object(engine->level.get());
            debug("XIIIEngine::Select() Level destroyed\n");
            break;
        case XIIILevel::kEmpty:
            log_level("Emptying", engine->level.get());
            call(XIIILevel::kOnEmpty);
            media(MediaList::stop);
            engine->level->clear();
            call(XIIILevel::kClearSources);
            debug("XIIIEngine::Select() Level Emptied\n");
            break;
        case XIIILevel::kFreeze:
            log_level("Freezing", engine->level.get());
            call(XIIILevel::kOnFreeze);
            media(MediaList::freeze);
            call(XIIILevel::kUnloadSources);
            debug("XIIIEngine::Select() Level frozen\n");
            break;
        case XIIILevel::kPause:
            log_level("Pausing", engine->level.get());
            call(XIIILevel::kOnPause);
            media(MediaList::freeze);
            debug("XIIIEngine::Select() Level paused\n");
            break;
        }
    }
    engine->level = engine->next_level;
    engine->next_level.value = 0;
    if (engine->level && engine->level->count > 0) {
        log_level("Resuming", engine->level.get());
        call(XIIILevel::kLoadSources);
        engine->level->resume_animation();
        media(MediaList::unfreeze);
        call(XIIILevel::kOnResume);
        engine->resume_animation();
        engine->level->debug_dump(true);
        debug("XIIIEngine::Select() Level resumed\n");
    } else if (engine->level) {
        log_level("Starting", engine->level.get());
        call(XIIILevel::kOnStart);
        engine->level->populate();
        if (engine->loading) port::virtual_call<void>(engine, kSetLoading, false);
        else engine->start_animation();
        debug("XIIIEngine::Select() Level started\n");
    }
    engine->flags &= ~kSelecting;
}
void XIIIEngine::finish_populate() {
    stop_animation();
    port::virtual_call<void>(this, kSetPostPopulate, false);
    level->destroy_tagged();
    port::virtual_call<void>(level.get(), XIIILevel::kDestroyMarkedSources);
    port::virtual_call<void>(level.get(), XIIILevel::kDoPostPopulate);
    port::virtual_call<void>(level.get(), XIIILevel::kOnPostPopulate);
    start_animation();
}
bool XIIIEngine::Own::can_terminate(XIIIEngine* engine) {
    XIIILevel* const level = engine->level.get();
    if (engine->loading || !level || !level->list || !level->first) return true;
    return port::virtual_call<bool>(level, XIIILevel::kCanTerminate);
}
void XIIIEngine::retire(XIIIObject* object) {
    if (!object) return;
    if (auto* const animator = object_cast<XIIIAnimator>(object)) animator->stop_animation();
    auto* const node = static_cast<XIIINode*>(object);
    if (node->list) node->list->remove(node);
    node->dereference();
    retired->append(node);
}

// ---- clock ---------------------------------------------------------------------------------------------
void XIIIEngine::Own::do_timer(XIIIEngine* engine) {
    if (engine->next_level) port::virtual_call<void>(engine, kSelect);
    if (!engine->level) engine->debug_and_exit();
    if (engine->post_populate) engine->finish_populate();
    if (engine->animating) port::virtual_call<void>(engine, kAnimate);
}
void XIIIEngine::Own::animate(XIIIEngine* engine) {
    platform::begin_screen_update();
    if (engine->level) engine->level->timer(); // the original reports a missing level as an exception
    engine->select_frame();
    if (between_steps.wanted && between_steps.wanted()) {
        // Animations and input wait until the last picture, so the game finds everything where a single picture would have left it.
        engine->pass = Pass::Draw;
        do {
            engine->animate_frame();
            between_steps.show();
        } while (between_steps.next());
        engine->pass = Pass::Advance;
        engine->animate_frame();
        engine->pass = Pass::Whole;
        between_steps.finish();
    } else {
        engine->animate_frame();
        platform::end_screen_update();
    }
    if (engine->retired->first) engine->retired->clear();
}
void XIIIEngine::Own::do_start(XIIIEngine* engine) {
    if (!engine->level && !engine->next_level) return;
    if (engine->level) engine->level->start_animation();
    if (engine->loading) return;
    platform::start_timer(engine->clock);
    platform::start_input();
}
void XIIIEngine::Own::do_stop(XIIIEngine* engine) {
    platform::stop_input();
    platform::stop_timer(engine->clock);
    if (engine->level) engine->level->stop_animation();
}
void XIIIEngine::Own::do_pause(XIIIEngine* engine) {
    platform::stop_input();
    platform::stop_timer(engine->clock);
    if (engine->level) engine->level->pause_animation();
}
void XIIIEngine::Own::do_resume(XIIIEngine* engine) {
    if (!engine->loading) {
        platform::start_timer(engine->clock);
        platform::start_input();
    }
    if (engine->level) engine->level->resume_animation();
}
void XIIIEngine::Own::do_populate(XIIIEngine* engine) {
    port::virtual_call<void>(engine, kSetFramesPerPulse, 0);
    port::virtual_call<void>(engine, kSetPulseDuration, 0);
}
uint32_t XIIIEngine::Own::set_frames_per_pulse(XIIIEngine* engine, uint32_t frames) {
    if (frames && frames <= engine->frames_per_pulse) return engine->frames_per_pulse;
    engine->frames_per_pulse = frames ? frames : 12;
    platform::set_timer(engine->clock, engine->frames_per_pulse, engine->pulse_duration);
    return engine->frames_per_pulse;
}
uint32_t XIIIEngine::Own::set_pulse_duration(XIIIEngine* engine, uint32_t duration) {
    if (!duration) duration = 1000;
    if (engine->frames_per_pulse) platform::set_timer(engine->clock, engine->frames_per_pulse, duration);
    return engine->pulse_duration = duration;
}

// ---- cursor and fonts ----------------------------------------------------------------------------------
XIIINode* XIIIEngine::Own::set_mouse(XIIIEngine* engine, XIIINode* node) {
    if (!node || node == engine->mouse.get() || !node->data || node->list.get() != engine->mice.get()) return nullptr;
    engine->end_reference_to(engine->mouse.get());
    engine->mouse.value = guest::to_guest(node);
    engine->refer_to(node);
    port::virtual_call<void>(engine->mouse.get(), kSelectCursor);
    return engine->mouse.get();
}
XIIINode* XIIIEngine::add_mouse(const char* name) {
    XIIINode* const node = mice->add_loaded(name);
    if (node && !node->data) { destroy_object(node); return nullptr; }
    return mouse ? node : port::virtual_call<XIIINode*>(this, kSetMouse, node);
}
void XIIIEngine::show_cursor(bool show) {
    if (show) {
        if (cursor_count++ || !mouse) return;
        port::virtual_call<void>(mouse.get(), kSelectCursor);
        platform::enable_cursor();
    } else if (cursor_count && !--cursor_count && mouse) platform::disable_cursor();
}
int32_t XIIIEngine::set_cursor_count(int32_t count) {
    cursor_count = count;
    if (mouse) count ? platform::enable_cursor() : platform::disable_cursor();
    return cursor_count;
}
XIIINode* XIIIEngine::Own::set_font(XIIIEngine* engine, XIIINode* node) {
    engine->end_reference_to(engine->font.get());
    engine->font.value = guest::to_guest(node);
    if (node) engine->refer_to(node);
    else if (engine->fonts && engine->fonts->first) port::virtual_call<void>(engine, kSetFont, engine->fonts->first.get()); // the original calls itself without end when there are no fonts
    return engine->font.get();
}
XIIINode* XIIIEngine::Own::set_system_font(XIIIEngine* engine, XIIINode* node) {
    engine->end_reference_to(engine->system_font.get());
    engine->system_font.value = guest::to_guest(node);
    engine->refer_to(node);
    return engine->system_font.get();
}
XIIINode* XIIIEngine::Own::create_system_font(XIIIEngine* engine) {
    port::virtual_call<void>(engine, kSetSystemFont, kAddFont(engine->fonts.get(), GuestText("Font"), 16, 6, 3, 14));
    if (!engine->system_font) return nullptr;
    for (int i = 0; i < int(std::size(kLetterWidths)); ++i) if (kLetterWidths[i] >= 0) kSetWidth(engine->system_font.get(), kLetterWidths[i], int8_t(i + ' '), 0);
    if (!engine->font) port::virtual_call<void>(engine, kSetFont, engine->system_font.get());
    return engine->system_font.get();
}
int32_t XIIIEngine::Own::set_bevel_width(XIIIEngine* engine, int32_t value) {
    if (value < 0) return engine->bevel_width;
    engine->label_distance = 2 * value;
    return engine->bevel_width = value;
}

// ---- pictures ------------------------------------------------------------------------------------------
XIIIGraphicNode* XIIIEngine::show_picture(const char* name) {
    if (!loading) return nullptr;
    XIIIGraphicNode* const picture = graphics->add_file_at(name, 0, 0, false);
    if (!picture) return nullptr;
    platform::begin_screen_update();
    picture->render_to(viewport, screen_width / 2 - picture->width / 2, screen_height / 2 - picture->height / 2);
    platform::end_screen_update();
    return picture;
}
void XIIIEngine::Own::load_file_icons(XIIIEngine*, bool again) {
    const auto load = [](uint32_t first, uint32_t last) {
        for (uint32_t i = first; i <= last; ++i) {
            port::Temporary<std::array<char, 260>> name;
            platform::get_icon_name(i, name->data());
            XIIIGraphicNode* const picture = the_engine()->graphics->add_file_at(name->data(), 0, 0, false);
            platform::set_icon_data(i, guest::to_guest(picture));
            if (picture) port::virtual_call<void>(picture, XIIIGraphicNode::kSetDefaultSourceKey);
        }
    };
    const uint32_t first = platform::get_first_standard_file_info();
    if (!again && platform::get_icon_data(first)) return;
    load(first, platform::get_last_standard_file_info());
    if (const uint32_t last = platform::get_last_custom_file_info()) load(platform::get_first_custom_file_info(), last);
}

// ---- input ---------------------------------------------------------------------------------------------
bool XIIIEngine::Own::pass_on(Event event, Input* input) {
    auto* const sprite = object_cast<XIIISprite>(input->sprite.get());
    if (!sprite || !port::virtual_call<bool>(sprite, XIIISprite::kCanUseInput)) return false;
    if (!(event <= kKeyPress ? sprite->uses_keyboard : event <= kMouseLeave ? sprite->uses_mouse : sprite->uses_joystick)) return false;
    if (event == kMouseLeave) sprite->mouse_inside = false;
    else if (event > kKeyPress) {
        const int32_t y = sprite->y_in_cell(input->y);
        sprite->find_mouse(sprite->x_in_cell(input->x), y);
    }
    return port::virtual_call<bool>(sprite, XIIISprite::kKeyDown + uint32_t(event), input);
}

// ---- debugging -----------------------------------------------------------------------------------------
void XIIIEngine::Own::debug_dump(XIIIEngine* engine, bool only_missing) {
    if (!debug_mode()) return;
    const auto name = [](const port::Ptr<XIIINode>& node) { if (node && node->name) debug(":{}", node->name.get()); };
    write_debug_text("DUMP: Dumping the engine data...\n");
    debug("DUMP: {} (Level={:08X}, NewLevel={:08X}, Mouse={:08X}", engine->class_name(), engine->level.value, engine->next_level.value, engine->mouse.value);
    name(engine->mouse);
    debug(", Font={:08X}", engine->font.value);
    name(engine->font);
    debug(", FramesPerPulse={}, PulseDuration={}, Developing={}, FrameCounter={})\n", int32_t(engine->frames_per_pulse), int32_t(engine->pulse_duration), int(engine->generating), int32_t(engine->frame_counter));
    for (XIIIList* const list : {static_cast<XIIIList*>(engine->graphics.get()), engine->mice.get(), engine->fonts.get(), engine->joysticks.get(), engine->retired.get()}) if (list) list->debug_dump(only_missing);
    write_debug_text("DUMP: End of the engine data \n");
    write_debug_text("DUMP: Continuing to dump the level list...\n");
    XIIIList::Own::debug_dump(engine, only_missing);
    write_debug_text("DUMP: End of the level list\n");
}
void XIIIEngine::debug_system() {
    if (!debug_mode() || !level) return;
    level->debug_dump(true);
    if (debug_level() != 4) return;
    const bool was_animating = animating, had_cursor = cursor_count != 0;
    if (was_animating) pause_animation();
    if (had_cursor) hide_cursor();
    port::virtual_call<void>(this, kSetLoading, true);
    show_picture(GuestText("Debug"));
    debug_dump(false);
    port::virtual_call<void>(this, kSetLoading, false);
    if (had_cursor) show_cursor(true);
    if (was_animating) resume_animation();
}
void XIIIEngine::debug_and_exit() {
    debug_system();
    platform::exit_program();
}

// ---- beginning and end ---------------------------------------------------------------------------------
void XIIIEngine::Own::do_abort_reference_to(XIIIEngine* engine, XIIIObject* object) {
    if (object == engine->mouse.get()) {
        engine->cursor_count = 0;
        if (engine->mouse) platform::disable_cursor();
        engine->mouse.value = 0;
    } else if (object == engine->font.get()) engine->font.value = 0;
}
void XIIIEngine::Own::do_free(XIIIEngine* engine) {
    engine->prevent_animation();
    destroy(&engine->retired);
    if (engine->clock) platform::destroy_timer(engine->clock);
    engine->clock = 0;
    destroy(&engine->joysticks);
    destroy(&engine->fonts);
    destroy(&engine->mice);
    destroy(&engine->graphics);
    if (engine->viewport) platform::destroy_viewport(engine->viewport);
    engine->viewport = 0;
    XIIIAnimator::Own::do_free(engine);
}
XIIIEngine* construct_engine(const Library& library, XIIIEngine* engine) {
    construct_animator(library, engine);
    engine->table = library.at(library.engine);
    guest::ref<addr>(kProgram.at(kTheEngine)) = guest::to_guest(engine);
    Random(library).seed(platform::get_system_up_time());
    engine->level.value = engine->next_level.value = engine->retired.value = engine->graphics.value = engine->mice.value = engine->mouse.value = 0;
    engine->fonts.value = engine->font.value = engine->system_font.value = engine->joysticks.value = 0;
    engine->viewport = engine->clock = 0;
    engine->cursor_count = 0;
    engine->screen_width = platform::screen_width();
    engine->screen_height = platform::screen_height();
    engine->bits_per_pixel = platform::bits_per_pixel();
    engine->frames_per_pulse = 12;
    engine->pulse_duration = 1000;
    engine->legacy_defaults[0] = 24;
    engine->legacy_defaults[1] = 16;
    engine->nonnegative_option = engine->label_distance = 4;
    engine->bevel_width = 2;
    engine->bevel_style = 33;
    const auto gray = [](uint8_t v) { return platform::Color{v, v, v}; };
    engine->transparent_color = {255, 0, 255};
    const platform::Color colors[] = {gray(0xff), gray(0xff), gray(0x7f), gray(0x7f), gray(0xbf), gray(0xaf), gray(0xaf), {0x3f, 0, 0}};
    std::copy(std::begin(colors), std::end(colors), engine->colors);
    engine->generating = engine->loading = engine->post_populate = engine->printing = false;

    const auto name = [&](const std::string& text) { return text_of_module(library, text); };
    port::Ptr<char>* next = engine->picture_names;
    for (const char* const picture : {"Left", "Right", "Up", "Down", "Top", "Bottom", "Thumb", "No", "Yes", "Off", "On", "Drop", "Pull", "All", "Back", "Refresh", "Accept", "Reject"})
        for (const char state : {'A', 'H', 'D', 'P'}) {
            next->value = name(std::string("_") + (next < engine->picture_names + 64 ? 'B' : 'I') + state + picture);
            ++next;
        }
    for (; next != std::end(engine->picture_names); ++next) next->value = 0;
    next = engine->file_picture_names;
    for (const char* const picture : {"_SubMenu", "_UnknownDisk", "_NoRoot", "_RemovableDisk", "_FixedDisk", "_RemoteDisk", "_CDROMDisk", "_RAMDisk", "_ClosedFolder", "_OpenFolder", "_SystemFolder", "_HiddenFolder",
             "_HiddenFile", "_SystemFile"}) (next++)->value = name(picture);

    for (uint32_t i = 0; i < XIIIEngine::kEvents; ++i) engine->input_handlers[i] = library.at(kEventFunctions[i]);
    platform::set_input_handlers(guest::to_guest(engine) + offsetof(XIIIEngine, input_handlers));
    engine->viewport = platform::create_viewport(0, 0, engine->screen_width, engine->screen_height);
    engine->graphics.value = guest::to_guest(create_graphic_list(library));
    engine->mice.value = guest::to_guest(create_list(0x34, 0x46e640));
    if (!engine->add_mouse(GuestText("Mouse"))) engine->add_mouse(GuestText("_Cursor"));
    engine->fonts.value = guest::to_guest(create_list(0x34, 0x465df0));
    engine->joysticks.value = guest::to_guest(create_list(0x34, 0x46e4f0));
    kFindJoysticks(engine->joysticks.get());
    engine->clock = platform::create_timer(library.at(kTimerFunction), engine->frames_per_pulse, engine->pulse_duration);
    const auto retired = guest::ptr<XIIIList>(allocate(sizeof(XIIIList)));
    engine->retired.value = retired ? guest::to_guest(construct_xiii_list(library, retired)) : 0;
    return engine;
}

// ---- called by the platform layer ----------------------------------------------------------------------
void destroy_engine() {
    if (!the_engine()) return;
    destroy_object(the_engine());
    guest::ref<addr>(kProgram.at(kTheEngine)) = 0;
}
void engine_timer() {
    const uint32_t start = platform::get_system_up_time();
    if (XIIIEngine* const engine = the_engine()) engine->timer();
    guest::ref<uint32_t>(kProgram.at(kTimerDuration)) = platform::get_system_up_time() - start;
}
bool engine_can_terminate() { return !the_engine() || port::virtual_call<bool>(the_engine(), XIIIEngine::kCanTerminate); }
void engine_store_memory() { if (the_engine() && the_engine()->level) the_engine()->level->store_memory(); }
void engine_restore_memory() { if (the_engine() && the_engine()->level) the_engine()->level->restore_memory(); }
void fill_application_data() {
    guest::ref<ApplicationData>(kProgram.at(kApplicationData)) = {guest::ref<addr>(kProgram.at(kProgramTitle)), kProgram.at(kCanTerminateFunction), kProgram.at(kBuildName),
        kProgram.at(kStoreFunction), kProgram.at(kRestoreFunction)};
}
bool populate_list(XIIIList* list) {
    if (list) list->populate();
    return list != nullptr;
}
void get_mouse_position(void*, int32_t* x, int32_t* y) { platform::get_cursor_position(x, y); }
} // namespace hgn::base
