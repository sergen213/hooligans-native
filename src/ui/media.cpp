#include "ui/media.h"
#include "base/stream.h"
#include "ui/tables.h"

namespace hgn::ui {
namespace media_list {
XIIISortedList* construct(XIIISortedList* list) {
    construct_sorted_list(kProgram, list);
    use_table(list, tables::kMediaList);
    XIIIList::Own::set_unique(list, true);
    return list;
}
} // namespace media_list
namespace sound_list {
XIIISortedList* construct(XIIISortedList* list) {
    media_list::construct(list);
    use_table(list, tables::kSoundList);
    return list;
}
XIIIMediaNode* add_copy(XIIIList* list, XIIIMediaNode* sound) {
    if (!sound || sound->list.get() != list) return nullptr;
    XIIINode* const copy = list->create_node();
    if (!list->append(copy)) return nullptr;
    if (copy->set_name(sound->name.get()) && call<addr>(copy, XIIINode::kSetData, platform::duplicate_sound(sound->data))) return static_cast<XIIIMediaNode*>(copy);
    destroy_object(copy);
    return nullptr;
}
} // namespace sound_list
namespace movie_list {
MovieList* construct(MovieList* list) {
    media_list::construct(list);
    use_table(list, tables::kMovieList);
    list->graphics.value = 0;
    return list;
}
XIIIMediaNode* add(XIIIList* list, const char* file, bool stretch, bool with_picture) {
    auto* const movie = static_cast<XIIIMediaNode*>(list->add_named(file));
    if (!movie || movie->data) return movie;
    if (call<addr>(movie, XIIINode::kLoad) && (!with_picture || call<addr>(movie, MovieNode::kCreatePicture, stretch))) return movie;
    destroy_object(movie);
    return nullptr;
}
} // namespace movie_list

namespace {
// The state of a sound or a film: two bytes, whether it was loaded, and whether it has something at all.
bool read_state(XIIIStream* stream, bool* loaded) {
    port::Temporary<bool> first, shared;
    if (!stream->read_bool(&*first) || !stream->read_bool(&*shared)) return false;
    *loaded = *first;
    return true;
}
} // namespace

namespace sound {
XIIIMediaNode* construct(XIIIMediaNode* n) {
    construct_media_node(kProgram, n);
    use_table(n, tables::kSoundNode);
    return n;
}
bool load_state(XIIIMediaNode* n, XIIIStream* stream) {
    n->set_data(0);
    bool loaded;
    if (!read_state(stream, &loaded)) return false;
    if (!loaded) return true;
    const XIIILevel* const level = the_engine()->level.get();
    return level && level->sounds && call<addr>(n, XIIINode::kLoad);
}
addr load(XIIIMediaNode* n) {
    n->do_unload();
    if (n->name) n->set_data(platform::load_sound(n->name.get()));
    return n->data;
}
void unload(XIIIMediaNode* n) {
    if (!n->data) return;
    platform::stop_sound(n->data);
    platform::destroy_sound(n->data);
    n->set_data(0);
}
bool is_playing(XIIIMediaNode* n) { return platform::playing_sound(n->data); }
bool do_play(XIIIMediaNode* n) { return platform::play_sound(n->data, n->repeats); }
bool do_stop(XIIIMediaNode* n) { return platform::stop_sound(n->data); }
bool do_pause(XIIIMediaNode* n) { return platform::pause_sound(n->data); }
bool do_resume(XIIIMediaNode* n) { return platform::resume_sound(n->data); }
int32_t position(XIIIMediaNode* n) { return platform::get_sound_position(n->data); }
int32_t set_position(XIIIMediaNode* n, int32_t position) { return platform::set_sound_position(n->data, position); }
uint32_t size(XIIIMediaNode* n) { return platform::get_sound_size(n->data); }
int32_t volume(XIIIMediaNode* n) { return platform::get_sound_volume(n->data); }
int32_t set_volume(XIIIMediaNode* n, int32_t volume) { return platform::set_sound_volume(n->data, volume); }
int32_t pan(XIIIMediaNode* n) { return platform::get_sound_pan(n->data); }
int32_t set_pan(XIIIMediaNode* n, int32_t pan) { return platform::set_sound_pan(n->data, pan); }
} // namespace sound

namespace movie {
MovieNode* construct(MovieNode* n) {
    construct_media_node(kProgram, n);
    use_table(n, tables::kMovieNode);
    n->picture.value = n->clock.value = 0;
    n->width = n->height = 0;
    n->frame_duration = 0;
    return n;
}
void do_abort_reference_to(MovieNode* n, XIIIObject* object) {
    if (forget(n->picture, object)) n->do_unload();
    else forget(n->clock, object);
}
bool load_state(MovieNode* n, XIIIStream* stream) {
    n->set_data(0);
    bool loaded;
    if (!read_state(stream, &loaded)) return false;
    if (!loaded) return true;
    const XIIILevel* const level = the_engine()->level.get();
    if (!level || !level->movies) return false;
    return level->movies->find_name(n->name.get()) || call<addr>(n, XIIINode::kLoad);
}
bool save_state(XIIIMediaNode* n, XIIIStream* stream) {
    const bool shared = n->flags & 1;             // the data does not come from the file `name`
    return stream->write_byte(n->data && n->name && !shared) && stream->write_byte(n->data && shared);
}
addr load(MovieNode* n) {
    n->do_unload();
    if (n->name) n->set_data(platform::open_movie(n->name.get(), &n->width, &n->height, &n->frame_duration));
    return n->data;
}
void unload(MovieNode* n) {
    if (!n->data) return;
    platform::stop_movie(n->data);
    platform::close_movie(n->data);
    n->set_data(0);
}
XIIIGraphicNode* set_picture(MovieNode* n, XIIIGraphicNode* picture) {
    if (n->picture) {
        n->end_reference_to(n->picture.get());
        destroy_object(n->picture.get());
    }
    if (picture && platform::set_movie_display(n->data, picture->data)) {
        n->refer_to(picture);
        n->picture.value = guest::to_guest(picture);
    } else n->picture.value = 0;
    return n->picture.get();
}
XIIIGraphicNode* create_picture(MovieNode* n, bool stretch) {
    XIIIGraphicList* const graphics = n->list ? static_cast<MovieList*>(n->list.get())->graphics.get() : nullptr;
    XIIIGraphicNode* const picture = graphics ? graphics->add_empty(n->width, n->height) : nullptr;
    if (!picture) return nullptr;
    if (call<addr>(n, MovieNode::kSetPicture, picture)) {
        call(picture, XIIIGraphicNode::kSetStretch, stretch);
        return picture;
    }
    destroy_object(picture);
    return nullptr;
}
XIIIMediaNode* set_clock(MovieNode* n, XIIIMediaNode* clock) { return change_reference(n, n->clock, clock); }
void do_update(MovieNode* n) {
    if (!n->clock || !n->clock->receiver) return;
    const auto* const sprite = static_cast<const XIIISprite*>(n->clock->receiver.get());
    if (sprite->frame_counter % (2 * the_engine()->frames_per_pulse) || !n->clock->is_playing()) return; // every second pulse
    if (const int32_t now = n->clock->position(); now >= 0) n->set_position(now);
}
uint32_t frames_per_pulse(MovieNode* n) { return n->frame_duration ? the_engine()->pulse_duration / n->frame_duration : 0; }
bool is_playing(MovieNode* n) { return platform::playing_movie(n->data); }
bool do_play(MovieNode* n) { return platform::play_movie(n->data, n->repeats); }
bool do_stop(MovieNode* n) { return platform::stop_movie(n->data); }
bool do_pause(MovieNode* n) { return platform::pause_movie(n->data); }
bool do_resume(MovieNode* n) { return platform::resume_movie(n->data); }
int32_t position(MovieNode* n) { return platform::get_movie_position(n->data); }
int32_t set_position(MovieNode* n, int32_t position) { return platform::set_movie_position(n->data, position); }
uint32_t duration(MovieNode* n) { return platform::get_movie_duration(n->data); }
} // namespace movie

namespace mouse {
XIIIList* construct_list(XIIIList* list) {
    construct_xiii_list(kProgram, list);
    use_table(list, tables::kMouseList);
    XIIIList::Own::set_unique(list, true);
    return list;
}
MouseNode* construct(MouseNode* n) {
    construct_xiii_node(kProgram, n);
    use_table(n, tables::kMouseNode);
    n->left = n->top = 0;
    return n;
}
addr load(MouseNode* n) {
    n->do_unload();
    if (n->name) n->set_data(platform::load_cursor(n->name.get()));
    return n->data;
}
void unload(MouseNode* n) {
    if (n->data) platform::destroy_cursor(n->data);
    n->set_data(0);
}
void select(MouseNode* n) {
    if (!n->data) return;
    platform::select_cursor(n->data);
    platform::set_cursor_offset(n->left, n->top);
}
} // namespace mouse

namespace joystick {
XIIIList* construct_list(XIIIList* list) {
    construct_xiii_list(kProgram, list);
    use_table(list, tables::kJoystickList);
    return list;
}
void find_all(XIIIList* list) {
    list->clear();
    const uint32_t count = platform::supported_joysticks();
    for (uint32_t i = 0; i < count; ++i) {
        const addr device = platform::valid_joystick(i) ? platform::create_joystick(i) : 0;
        if (!device) continue;
        if (XIIINode* const node = list->append(list->create_node())) {
            node->set_id(int32_t(i));
            node->set_data(device);
        } else platform::destroy_joystick(device);
    }
}
XIIINode* construct(XIIINode* n) {
    construct_xiii_node(kProgram, n);
    use_table(n, tables::kJoystickNode);
    return n;
}
void unload(XIIINode* n) {
    if (!n->data) return;
    platform::destroy_joystick(n->data);
    n->set_data(0);
    n->set_id(0);
}
int32_t set_emulation(XIIINode* n, int32_t emulation) { return platform::set_joystick_emulation(n->data, emulation); }
} // namespace joystick
} // namespace hgn::ui
