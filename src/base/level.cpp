#include "base/level.h"
#include "base/cell.h"
#include "base/debug.h"
#include "base/engine.h"
#include "base/stream.h"
#include <algorithm>
#include <cstring>
#include <format>

namespace hgn::base {
namespace {
// Classes that are not rewritten yet.
constexpr auto kThiscall = port::Convention::Thiscall;
using Animator = XIIIAnimator*;
constexpr port::Original<addr(addr sequence, XIIIGraphicNode*, int32_t, int32_t, int32_t)> kAddPicture{"hooligans", 0x466840, kThiscall};
constexpr port::Original<void(Animator gauge, int32_t left, int32_t top, int32_t minimum, int32_t maximum, const char*, const char*)> kSetUpGauge{"hooligans", 0x46d5b0, kThiscall};
constexpr port::Original<void(Animator button, int32_t left, int32_t top, int32_t, const char*, const char*, const char*, const char*, const char*, int32_t)> kSetUpButton{"hooligans", 0x469210, kThiscall};

addr create(const Library& library, uint32_t size, addr constructor) {
    const addr object = allocate(size);
    return object ? port::Original<addr(addr)>{library.module, constructor, kThiscall}(object) : 0;
}
int32_t middle(int32_t outer, int32_t inner) { return outer / 2 - inner / 2; }
} // namespace

// ---- graphics that Windows can take away ---------------------------------------------------------------
void SavedGraphic::Own::free(SavedGraphic* node) {
    if (node->copy) platform::destroy_graphic(node->copy);
    node->copy = node->graphic = 0;
    node->unlink();
}
SavedGraphic* create_saved_graphic(const Library& library, List*) {
    const auto node = guest::ptr<SavedGraphic>(allocate(sizeof(SavedGraphic)));
    if (!node) return nullptr;
    construct_node(library, node);
    node->table = library.at(library.saved_graphic);
    node->graphic = node->copy = 0;
    return node;
}
List* construct_saved_graphics(const Library& library, List* list) {
    construct_list(library, list);
    list->table = library.at(library.saved_graphics);
    return list;
}
void XIIILevel::Own::do_store_memory(XIIILevel* level) {
    if (!level->saved_graphics) return;
    port::Temporary<platform::Blit> all;
    const uint32_t memory = platform::get_graphic_memory();
    platform::reset_graphic_memory();
    level->saved_graphics->clear();
    const auto save = [&](XIIIGraphicList* graphics) {
        for (auto* node = static_cast<XIIIGraphicNode*>(graphics->first.get()); node; node = static_cast<XIIIGraphicNode*>(node->next.get())) {
            if (!node->data || !platform::volatile_graphic(node->data)) continue;
            auto* const saved = static_cast<SavedGraphic*>(level->saved_graphics->append(level->saved_graphics->create_node()));
            saved->graphic = node->data;
            saved->copy = platform::create_graphic(node->width, node->height, &node->fill_color);
            platform::graphic_to_graphic(saved->graphic, saved->copy, &*all);
        }
    };
    save(level->graphics.get());
    save(the_engine()->graphics.get());
    platform::set_graphic_memory(memory);
}
void XIIILevel::Own::do_restore_memory(XIIILevel* level) {
    if (!level->saved_graphics) return;
    port::Temporary<platform::Blit> all;
    for (auto* saved = static_cast<SavedGraphic*>(level->saved_graphics->first.get()); saved; saved = static_cast<SavedGraphic*>(saved->next.get()))
        if (platform::lost_graphic(saved->graphic)) platform::graphic_to_graphic(saved->copy, saved->graphic, &*all);
    level->saved_graphics->clear();
}
void XIIILevel::store_memory() {
    port::virtual_call<void>(this, kDoStoreMemory);
    port::virtual_call<void>(this, kOnStoreMemory);
}
void XIIILevel::restore_memory() {
    port::virtual_call<void>(this, kDoRestoreMemory);
    port::virtual_call<void>(this, kOnRestoreMemory);
}

// ---- pictures, sounds and films ------------------------------------------------------------------------
void XIIILevel::Own::do_free(XIIILevel* level) {
    destroy_object(level->saved_graphics.get());
    level->saved_graphics.value = 0;
    destroy_object(level->movies.get());
    level->movies.value = 0;
    destroy_object(level->sounds.get());
    level->sounds.value = 0;
    destroy_object(level->graphics.get());
    level->graphics.value = 0;
    XIIIAnimator::Own::do_free(level);
    XIIIEngine* const engine = the_engine(); // the original crashes without an engine
    if (engine && engine->level.get() == level) engine->level.value = 0;
    if (engine && engine->next_level.get() == level) engine->next_level.value = 0;
}
void XIIILevel::Own::do_clear(XIIILevel* level) {
    platform::stop_background();
    if (level->movies) level->movies->clear();
    if (level->sounds) level->sounds->clear();
    if (level->graphics) level->graphics->clear();
    XIIIAnimator::Own::do_clear(level);
}
void XIIILevel::Own::do_populate(XIIILevel* level) {
    if (!level->graphics) level->graphics.value = port::virtual_call<addr>(level, kCreateGraphicSource);
    if (!level->sounds) level->sounds.value = port::virtual_call<addr>(level, kCreateSoundSource);
    if (!level->movies) level->movies.value = port::virtual_call<addr>(level, kCreateMovieSource);
    if (level->movies) guest::ref<addr>(level->movies.value + sizeof(XIIISortedList)) = level->graphics.value; // where films get their pictures
}
addr XIIILevel::Own::create_sound_source(const Library& library, XIIILevel*) { return create(library, 0x38, 0x46d030); }
addr XIIILevel::Own::create_movie_source(const Library& library, XIIILevel*) { return create(library, 0x3c, 0x46e740); }
addr XIIILevel::Own::create_loader_button(const Library& library, XIIILevel*) { return create(library, 0x140, 0x46e920); }
addr XIIILevel::Own::create_gauge(const Library& library, XIIILevel*) { return create(library, 0x8c, 0x46d200); }

void XIIILevel::Own::unload_sources(XIIILevel* l) { l->movies->unload_all(); l->sounds->unload_all(); l->graphics->unload_all(); }
void XIIILevel::Own::clear_sources(XIIILevel* l) { l->movies->clear(); l->sounds->clear(); l->graphics->clear(); }
void XIIILevel::Own::mark_sources(XIIILevel* l) { l->movies->raise_tags(); l->sounds->raise_tags(); l->graphics->raise_tags(); }
void XIIILevel::Own::unmark_sources(XIIILevel* l) { l->movies->lower_tags(); l->sounds->lower_tags(); l->graphics->lower_tags(); }
void XIIILevel::Own::destroy_marked_sources(XIIILevel* l) { l->movies->destroy_tagged(); l->sounds->destroy_tagged(); l->graphics->destroy_tagged(); }
void XIIILevel::Own::load_sources(XIIILevel* l) { l->graphics->load_all(); l->sounds->load_all(); l->movies->load_all(); }

void XIIILevel::Own::debug_dump(XIIILevel* level, bool only_missing) {
    if (!debug_mode()) return;
    XIIIList::Own::debug_dump(level, only_missing);
    if (level->graphics) level->graphics->debug_dump(only_missing);
    if (level->sounds) level->sounds->debug_dump(only_missing);
    if (level->movies) level->movies->debug_dump(only_missing);
}
bool XIIILevel::Own::has_controls(XIIILevel* level) {
    for (XIIINode* cell = level->first.get(); cell; cell = cell->next.get())
        for (XIIINode* sprite = static_cast<XIIIList*>(cell)->first.get(); sprite; sprite = sprite->next.get()) if (object_cast<XIIIControl>(sprite)) return true;
    return false;
}

// ---- the picture while a level loads -------------------------------------------------------------------
void XIIILevel::preload(const Loader& l) {
    const auto& b = l.button;
    port::virtual_call<void>(this, kPreLoadSource, l.background, l.picture_left, l.picture_top, l.picture, l.gauge_left, l.gauge_top, l.gauge, l.gauge_back, l.sound, l.button_left, l.button_top, b[0], b[1], b[2], b[3], b[4]);
}
void XIIILevel::Own::preload_with_picture(XIIILevel* level, const char* background, const char* picture, int32_t gauge_left, int32_t gauge_top, const char* gauge, const char* gauge_back, const char* sound) {
    level->preload({background, -1, -1, picture, gauge_left, gauge_top, gauge, gauge_back, sound, 0, 0, {}});
}
void XIIILevel::Own::preload_at(XIIILevel* level, const char* background, int32_t picture_left, int32_t picture_top, const char* picture, int32_t gauge_left, int32_t gauge_top,
    const char* gauge, const char* gauge_back, const char* sound) {
    level->preload({background, picture_left, picture_top, picture, gauge_left, gauge_top, gauge, gauge_back, sound, 0, 0, {}});
}
void XIIILevel::Own::preload_with_button(XIIILevel* level, const char* background, const char* picture, int32_t gauge_left, int32_t gauge_top, const char* gauge, const char* gauge_back, const char* sound,
    int32_t button_left, int32_t button_top, const char* a, const char* b, const char* c, const char* d, const char* e) {
    level->preload({background, -1, -1, picture, gauge_left, gauge_top, gauge, gauge_back, sound, button_left, button_top, {a, b, c, d, e}});
}
void XIIILevel::add_loader_picture(XIIIGraphicNode* picture, int32_t left, int32_t top) {
    const XIIIEngine* const engine = the_engine();
    if (left < 0) left = middle(engine->screen_width, picture->width);
    if (top < 0) top = middle(engine->screen_height, picture->height);
    // A picture that is larger than the screen begins outside the cell.
    const int32_t w = left < 0 ? engine->screen_width : picture->width, h = top < 0 ? engine->screen_height : picture->height;
    port::virtual_call<void>(loader_cell.get(), XIIICell::kSetBounds, std::max(left, 0), std::max(top, 0), w, h);
    kAddPicture(loader_cell->add_sprite(std::min(left, 0), std::min(top, 0))->add_sequence(1, -1), picture, 0, 0, 1);
}
void XIIILevel::Own::preload(XIIILevel* level, const Loader& loader) {
    if (!loader.gauge) return;
    port::virtual_call<void>(the_engine(), XIIIEngine::kSetLoading, true);
    level->clear();
    port::virtual_call<void>(level, kClearSources);
    if (loader.background) the_engine()->show_picture(loader.background);
    level->loader_cell.value = port::virtual_call<addr>(level, kCreateCell);
    level->append(level->loader_cell.get());
    port::virtual_call<void>(level->loader_cell.get(), XIIICell::kSetBounds, 0, 0, the_engine()->screen_width, the_engine()->screen_height);
    level->loader_cell->populate();
    if (loader.picture)
        if (XIIIGraphicNode* const picture = level->graphics->add_file_at(loader.picture, 0, 0, false)) level->add_loader_picture(picture, loader.picture_left, loader.picture_top);
    level->loader_gauge.value = port::virtual_call<addr>(level, kCreateGauge);
    level->append(level->loader_gauge.get());
    kSetUpGauge(level->loader_gauge.get(), loader.gauge_left, loader.gauge_top, 0, 100, loader.gauge, loader.gauge_back);
    const auto& b = loader.button;
    if (b[0]) {
        level->loader_button.value = port::virtual_call<addr>(level, kCreateLoaderButton);
        level->loader_cell->append(level->loader_button.get());
        kSetUpButton(level->loader_button.get(), loader.button_left, loader.button_top, 0, b[0], b[1], b[2], b[3], b[4], 0);
    } else level->loader_button.value = 0;
    XIIINode* const sound = loader.sound ? level->sounds->add_loaded(loader.sound) : nullptr;
    port::virtual_call<void>(level, kDoPopulateLoader);
    port::virtual_call<void>(level, kOnPopulateLoader);
    for (XIIINode* cell = level->first.get(); cell; cell = cell->next.get()) static_cast<XIIICell*>(cell)->disable_all();
    level->raise_tags();
    port::virtual_call<void>(level, kMarkSources);
    the_engine()->start_animation();
    the_engine()->timer();
    port::virtual_call<void>(level, kDoPreLoadSource);
    port::virtual_call<void>(level, kOnPreLoadSource);
    for (XIIINode* cell = level->first.get(); cell; cell = cell->next.get()) static_cast<XIIICell*>(cell)->enable_all(nullptr);
    if (port::virtual_call<bool>(level, kHasControls)) the_engine()->show_cursor(true);
    if (sound) static_cast<XIIIMediaNode*>(sound)->play(nullptr);
    if (!level->loader_button) port::virtual_call<void>(the_engine(), XIIIEngine::kSetPostPopulate, true);
    level->loader_cell.value = level->loader_gauge.value = level->loader_button.value = 0;
}
// Writes the source code of a loader that shows the progress, for the developers.
void XIIILevel::Own::generate_source(XIIILevel* level, const char* file) {
    const XIIIEngine* const engine = the_engine();
    if (!engine->generating || !file || !level->graphics->count || !level->sounds->count) return;
    const auto memory = guest::ptr<XIIIFileStream>(allocate(sizeof(XIIIFileStream)));
    if (!memory) return;
    XIIIFileStream* const stream = construct_file_stream(memory);
    const auto print = [&](const std::string& text) { stream->write_chars(GuestText(text), false); };
    if (stream->open(file, 1, 1, 0, 1, 0)) {
        debug("XIIILevel::GenerateSource() (Source={}, Level={})\n", file, name_of(level));
        print(std::format("// {}: level pre-loader\n", file));
        print("// Generated by XIIILevel::GenerateSource()\n//\n");
        stream->write_byte_times('/', 70);
        print("\n\n");
        print("LoaderGauge()->SetMinimum(0);\n");
        const int32_t pixel_bytes = (engine->bits_per_pixel + 7) / 8;
        const auto size_of = [&](const XIIIGraphicNode* n) { return n->width * n->height * pixel_bytes; };
        const auto next = [](const XIIINode* n) { return static_cast<XIIIGraphicNode*>(n->next.get()); };
        int32_t total = 0, done = 0, part = 0;
        for (auto* n = static_cast<XIIIGraphicNode*>(level->graphics->first.get()); n; n = next(n)) if (n->name) total += size_of(n);
        for (XIIINode* n = level->sounds->first.get(); n; n = n->next.get()) total += int32_t(platform::get_sound_size(n->data));
        print(std::format("LoaderGauge()->SetMaximum({});\n", total));
        const int32_t average = total / (level->sounds->count + level->graphics->count);
        const auto progress = [&](int32_t bytes, const XIIINode* n) {
            part += bytes;
            if (part < average && n->next) return;
            done += part;
            part = 0;
            print(std::format("LoaderGauge()->SetProgress({});\n", done));
            print("Engine->Timer();\n");
        };
        for (auto* n = static_cast<XIIIGraphicNode*>(level->graphics->first.get()); n; n = next(n)) {
            if (!n->name) continue;
            print(std::format("GraphicSource()->Load(\"{}\",{},{});\n", n->name.get(), int32_t(n->blit.left), int32_t(n->blit.top)));
            progress(size_of(n), n);
        }
        part = 0;
        for (XIIINode* n = level->sounds->first.get(); n; n = n->next.get()) {
            print(std::format("SoundSource()->Load(\"{}\");\n", n->name ? n->name.get() : "(null)"));
            progress(int32_t(platform::get_sound_size(n->data)), n);
        }
        stream->close();
    }
    destroy_object(stream);
}

// ---- running -------------------------------------------------------------------------------------------
bool XIIILevel::Own::can_start(XIIILevel* level) {
    if (level->list) return true;
    debug("XIIILevel::CanStartAnimation() The level is not appended to an engine (Level={})\n", name_of(level));
    return false;
}
void XIIILevel::Own::do_timer(XIIILevel* level) {
    if (level->sounds) MediaList::update(level->sounds.get());
    if (level->sounds) MediaList::check(level->sounds.get());
    if (level->movies) MediaList::update(level->movies.get());
    if (level->movies) MediaList::check(level->movies.get());
    if (level->playing_audio) port::virtual_call<void>(level, kDoUpdateAudio);
    XIIIAnimator::Own::do_timer(level);
}
void XIIILevel::Own::do_animate_frame(XIIILevel* level) {
    XIIIAnimator::Own::do_animate_frame(level);
    if (pass == Pass::Draw) return;
    pass = Pass::Whole;                           // what the player does now may load something, which draws
    platform::handle_messages();
}
void XIIILevel::Own::do_update_audio(XIIILevel* level) {
    const XIIIEngine* const engine = the_engine();
    if (!level->audio_repeats_left || engine->frames_per_pulse < 2) return; // the original divides by zero with 1 step in a pulse
    if (engine->frame_counter % (engine->frames_per_pulse / 2)) return;
    const uint32_t track = platform::playing_cd_audio();
    if (track && track >= level->first_track && track <= level->last_track) return;
    const bool finished = level->audio_repeats_left > 0 && !--level->audio_repeats_left;
    level->playing_audio = !finished && platform::play_cd_audio(level->first_track, level->last_track);
    if (level->playing_audio) return;
    level->audio_repeats_left = 0;
    port::virtual_call<void>(level, kOnStopAudio);
}
bool XIIILevel::Own::play_audio(XIIILevel* level, uint32_t first, uint32_t last, int32_t repeat) {
    if (level->playing_audio) platform::stop_cd_audio();
    level->playing_audio = false;
    level->first_track = first;
    level->last_track = last;
    level->playing_audio = platform::play_cd_audio(first, last);
    if (!level->playing_audio) return false;
    level->audio_repeat = level->audio_repeats_left = repeat;
    port::virtual_call<void>(level, kOnPlayAudio);
    return true;
}
bool XIIILevel::Own::stop_audio(XIIILevel* level) {
    if (!level->playing_audio) return true;
    level->playing_audio = false;
    level->audio_repeat = level->audio_repeats_left = 0;
    const bool stopped = platform::stop_cd_audio();
    port::virtual_call<void>(level, kOnStopAudio);
    return stopped;
}
bool XIIILevel::Own::pause_audio(XIIILevel* level) {
    if (!level->playing_audio) return true;
    level->playing_audio = false;
    const bool paused = platform::pause_cd_audio();
    port::virtual_call<void>(level, kOnPauseAudio);
    return paused;
}
bool XIIILevel::Own::resume_audio(XIIILevel* level) {
    if (level->playing_audio) return true;
    level->playing_audio = platform::resume_cd_audio();
    if (!level->playing_audio) return false;
    port::virtual_call<void>(level, kOnResumeAudio);
    return true;
}
void XIIILevel::Own::on_pause(XIIILevel* level) {
    const XIIIEngine* const engine = the_engine();
    level->mouse = engine->mouse.value;
    level->cursor_count = engine->cursor_count;
    level->font = engine->font.value;
    level->frames_per_pulse = engine->frames_per_pulse;
    level->pulse_duration = engine->pulse_duration;
    level->engine_frame_counter = engine->frame_counter;
    level->engine_frame = engine->frame;
}
void XIIILevel::Own::on_resume(XIIILevel* level) {
    XIIIEngine* const engine = the_engine();
    port::virtual_call<void>(engine, XIIIEngine::kSetMouse, level->mouse);
    engine->set_cursor_count(level->cursor_count);
    port::virtual_call<void>(engine, XIIIEngine::kSetFont, level->font);
    port::virtual_call<void>(engine, XIIIEngine::kSetFramesPerPulse, level->frames_per_pulse);
    port::virtual_call<void>(engine, XIIIEngine::kSetPulseDuration, level->pulse_duration);
    engine->frame_counter = level->engine_frame_counter;
    engine->frame = level->engine_frame;
}
void XIIILevel::Own::on_start(XIIILevel*) { the_engine()->set_cursor_count(0); }

XIIILevel* construct_level(const Library& library, XIIILevel* level) {
    construct_animator(library, level);
    level->table = library.at(library.level);
    std::memset(reinterpret_cast<char*>(level) + sizeof(XIIIAnimator), 0, sizeof(XIIILevel) - sizeof(XIIIAnimator));
    level->can_leave = true;
    const auto saved = guest::ptr<List>(allocate(sizeof(List)));
    level->saved_graphics.value = saved ? guest::to_guest(construct_saved_graphics(library, saved)) : 0;
    return level;
}
XIIILevel* create_level(const Library& library) {
    const auto level = guest::ptr<XIIILevel>(allocate(sizeof(XIIILevel)));
    return level ? construct_level(library, level) : nullptr;
}
} // namespace hgn::base
