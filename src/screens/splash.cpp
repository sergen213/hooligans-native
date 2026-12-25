#include "screens/splash.h"
#include "screens/tables.h"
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
    return s;
}
void on_stop_movie(FilmSprite* s, XIIIMediaNode*) {
    the_engine()->retire(s->movie.get());
    s->prevent_animation();
    switch (s->purpose) {
    case FilmSprite::kIntroduction: menu::go_to_page(HGMenuLevel::kAfterIntroduction); break;
    case FilmSprite::kBriefing: menu::start_level(1); break;
    case FilmSprite::kMission: menu::start_level(3); break;
    case FilmSprite::kEnd: menu::play_credits(); break;
    case FilmSprite::kCredits: menu::end_credits(); break;
    default: break;
    }
}
bool on_key_down(FilmSprite* s, Input*) {         // only the button ends the film about a mission
    if (s->purpose != FilmSprite::kBriefing) s->film()->stop();
    return true;
}
bool on_mouse_down(FilmSprite* s, Input*) {
    s->film()->stop();
    return true;
}
} // namespace film_sprite
} // namespace hgn::screens
