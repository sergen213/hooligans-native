#pragma once
// HGFadeIn: a picture that appears and goes again before the menu; HGMovieSprite: a film with the subtitles below it.
#include "base/media.h"
#include "screens/menu.h"

namespace hgn::screens {
#pragma pack(push, 1)
struct SplashPage : XIIIPage {
    enum Which : int32_t { kPublisher, kDeveloper, kSkipped = 10 };
    enum Phase : int32_t { kAppears, kStays, kDisappears, kGone };
    int32_t which;
    int32_t step;                                 // of the brightness in each frame
    int32_t wait;                                 // frames at full brightness
    int32_t brightness, waited;
    int32_t phase;
    Ptr<const char> sound_file;
    addr sound;
};
static_assert(sizeof(SplashPage) == 0x176);
struct FilmSprite : XIIISprite {
    enum Purpose : int32_t { kNone, kIntroduction, kBriefing, kMission, kEnd, kCredits };
    int32_t purpose;                              // says what comes after the film

    XIIIMediaNode* film() const { return static_cast<XIIIMediaNode*>(movie.get()); }
};
static_assert(sizeof(FilmSprite) == 0xc0);
#pragma pack(pop)

namespace splash {
SplashPage* construct(SplashPage*);
void set_up(SplashPage*, int32_t which, const char* sound_file, int32_t step, int32_t wait);
void on_force(SplashPage*);
void on_select_frame(SplashPage*);
bool on_key_down(SplashPage*, Input*);            // Escape ends all of them
} // namespace splash
namespace film_sprite {
FilmSprite* construct(FilmSprite*);
// Only the picture is required. A failed start has no stop notification, so finish it here.
// The continuation can start the next film on the very same sprite.
bool start_scene(FilmSprite::Purpose purpose, const char* film, const char* subtitles, auto start, auto finish) {
    XIIIMediaNode* const picture = film && *film ? start(film, nullptr) : nullptr;
    if (!picture) {
        finish(purpose);
        return false;
    }
    if (subtitles && *subtitles) start(subtitles, picture);
    return true;
}
bool play_scene(HGMenuLevel*, FilmSprite::Purpose, const char* film, const char* subtitles = nullptr);
void skip(FilmSprite*);
void on_stop_movie(FilmSprite*, XIIIMediaNode*);
bool on_key_down(FilmSprite*, Input*);
bool on_mouse_down(FilmSprite*, Input*);
} // namespace film_sprite
} // namespace hgn::screens
