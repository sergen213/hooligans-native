#include "screens/splash.h"
#include "screens/tables.h"
#include "ui/media.h"
#include "ui/sprite.h"

namespace hgn::screens {
namespace splash {
namespace { void show_brightness(SplashPage* p) { p->paper->set_alpha_factor(uint8_t(p->brightness)); } }
SplashPage* construct(SplashPage* p) {
    construct_page(kProgram, p);
    use_table(p, tables::kFade);
    sprite::set_uses_input(p, true);
    return p;
}
void set_up(SplashPage* p, int32_t which, const char* sound_file, int32_t step, int32_t wait) {
    p->which = which;
    p->step = step;
    p->wait = wait;
    p->sound_file.value = guest::to_guest(sound_file);
}
void on_force(SplashPage* p) {
    p->brightness = p->waited = 0;
    p->phase = SplashPage::kAppears;
    show_brightness(p);
    p->sound = platform::load_sound(p->sound_file.get());
    platform::play_sound(p->sound, 1);
}
void on_select_frame(SplashPage* p) {
    switch (p->phase) {
    case SplashPage::kAppears:
        p->brightness += p->step;
        if (p->brightness >= 255) {
            p->brightness = 255;
            p->phase = SplashPage::kStays;
        }
        show_brightness(p);
        break;
    case SplashPage::kStays:
        if (++p->waited >= p->wait) p->phase = SplashPage::kDisappears;
        break;
    case SplashPage::kDisappears:
        p->brightness -= p->step;
        if (p->brightness <= 0) {
            p->brightness = 0;
            p->phase = SplashPage::kGone;
        }
        show_brightness(p);
        break;
    case SplashPage::kGone:
        platform::stop_sound(p->sound);
        platform::destroy_sound(p->sound);
        p->prevent_animation();
        if (p->which == SplashPage::kPublisher) menu::go_to_page(HGMenuLevel::kDeveloper);
        else if (p->which == SplashPage::kDeveloper) menu::go_to_page(HGMenuLevel::kIntroduction);
        else if (p->which == SplashPage::kSkipped) menu::go_to_page(HGMenuLevel::kAfterIntroduction);
        break;
    default: break;
    }
}
bool on_key_down(SplashPage* p, Input* input) {
    constexpr uint32_t kEscape = 27;
    if (input->key == kEscape) {
        p->which = SplashPage::kSkipped;
        p->phase = SplashPage::kGone;
    }
    return true;
}
} // namespace splash

namespace film_sprite {
FilmSprite* construct(FilmSprite* s) {
    sprite::construct(s);
    use_table(s, tables::kFilmSprite);
    sprite::set_uses_input(s, true);
    s->purpose = FilmSprite::kNone;
    return s;
}
namespace {
void finish(int32_t purpose) {
    switch (purpose) {
    case FilmSprite::kIntroduction: menu::go_to_page(HGMenuLevel::kAfterIntroduction); break;
    case FilmSprite::kBriefing: menu::start_level(1); break;
    case FilmSprite::kMission: menu::start_level(3); break;
    case FilmSprite::kEnd: menu::play_credits(); break;
    case FilmSprite::kCredits: menu::end_credits(); break;
    default: break;
    }
}
} // namespace
bool play_scene(HGMenuLevel* m, FilmSprite::Purpose purpose, const char* film, const char* subtitles) {
    const auto start = [&](const char* file, XIIIMediaNode* clock) -> XIIIMediaNode* {
        FilmSprite* const s = clock ? m->subtitles.get() : m->film_sprite.get();
        const bool intro = purpose == FilmSprite::kIntroduction;
        if (!intro && purpose != FilmSprite::kBriefing) s->set_location(0, clock ? 440 : 40);
        const port::Temporary<Color> black;
        XIIIMediaNode* const movie = sprite::open_movie(s, file, &*black, intro, false);
        if (!movie) return nullptr;
        s->start_animation();
        if (!movie->play(s)) {
            the_engine()->retire(movie);
            s->prevent_animation();
            return nullptr;
        }
        s->purpose = purpose;
        if (!intro) movie->set_position(0);
        if (clock) call(movie, MovieNode::kSetClock, clock);
        return movie;
    };
    return start_scene(purpose, film, subtitles, start, finish);
}
void on_stop_movie(FilmSprite* s, XIIIMediaNode* movie) {
    if (!movie || movie != s->film()) return;
    const int32_t purpose = s->purpose;
    s->purpose = FilmSprite::kNone;
    the_engine()->retire(movie);
    s->prevent_animation();
    finish(purpose);
}
void skip(FilmSprite* s) {
    // At EOF stop() can clear started before the media list gets to send its notification.
    if (XIIIMediaNode* const movie = s->film(); movie && !movie->stop()) on_stop_movie(s, movie);
}
bool on_key_down(FilmSprite* s, Input*) {         // only the button ends the film about a mission
    if (s->purpose != FilmSprite::kBriefing) skip(s);
    return true;
}
bool on_mouse_down(FilmSprite* s, Input*) {
    skip(s);
    return true;
}
} // namespace film_sprite
} // namespace hgn::screens
