#include "play/pace_keys.h"
#include "match/session.h"
#include "platform/events.h"
#include "play/game.h"
#include "play/panels.h"
#include "play/parts.h"
#include "play/running.h"
#include "play/sounds.h"
#include "ui/selector.h"
#include <cstring>
#include <optional>
#include <vector>

namespace hgn::play::pace_keys {
namespace {
enum class Wish { Pause, Faster, Slower, Back };

Choice g_choice;
std::vector<addr> g_resting;                      // animators for which time stands still; not empty: a pause

bool is_paused() { return !g_resting.empty(); }
bool rests(const XIIIAnimator* a) { return std::ranges::contains(g_resting, guest::to_guest(a)); }

// ---- lines in the message window
constexpr const char *kPauseLine = "pause", *kSpeedLine = "speed"; // names of the pages
void remove_line(const char* name) {
    MessageWindow* const w = panels::messages();
    for (XIIINode *n = w->first.get(), *next; n; n = next) {
        next = n->next.get();
        if (n->name && !std::strcmp(n->name.get(), name)) panels::remove_message(w, static_cast<XIIIPage*>(n));
    }
}
void show_line(const char* name, const char* text, int32_t steps) { // -1: until it is removed
    constexpr port::Original<XIIIPage*(MessageWindow*, const char*, int32_t)> show_message{"hooligans", 0x41a730, port::Convention::Thiscall};
    remove_line(name);
    show_message(panels::messages(), parts::Name(text), steps)->set_name(parts::Name(name));
}

// ---- pause
template <class F> void each_sound(F f) {         // not the music
    for (XIIIList* const all : {static_cast<XIIIList*>(sounds::controller()), static_cast<XIIIList*>(the_mission()->sounds.get())})
        for (XIIINode* n = all->first.get(); n; n = n->next.get()) f(static_cast<XIIIMediaNode*>(n));
}
void begin_pause() {
    g_resting = {tile_layer().value, thing_layer().value, projectile_layer().value, desktop().value};
    for (const XIIINode* text = panels::messages()->first.get(); text; text = text->next.get()) g_resting.push_back(guest::to_guest(text)); // the player may want to read it
    XIIIAnimator::rests = &rests;
    each_sound([](XIIIMediaNode* s) { if (s->is_playing()) s->pause(); }); // and not frozen, as the menu does it: the menu may come and go in the pause
    show_line(kPauseLine, "PAUSED (PRESS P TO GO ON)", -1);
}
void forget_pause() {
    g_resting.clear();
    XIIIAnimator::rests = nullptr;
}
void end_pause() {
    forget_pause();
    each_sound([](XIIIMediaNode* s) { if (s->paused) s->resume(); });
    SoundController* const c = sounds::controller();
    sounds::set_ear(c, c->ear_x, c->ear_y);       // the view may have moved
    remove_line(kPauseLine);
}
// The waiting orders are carried out at once, with the number of the step that waits. That step then finds what it would have found if they
// had all been given in front of it. So the player sees whom he has selected, and a saved game knows his orders.
bool stands_still(RunningMission* m) {
    if (!is_paused()) return false;
    match::run_step(m->step);
    mission::scroll(m);
    layers::do_select_frame_things(thing_layer().get()); // who has come into view needs his place among the others
    ui::selector::do_select_frame(static_cast<ui::XIIISelector*>(m->selector.get()));
    return true;
}

// ---- speed
void change_speed(RunningMission* m, Wish wish) {
    const int32_t before = running::game_speed(m), stage = wish == Wish::Faster ? faster(before) : slower(before);
    if (wish == Wish::Back) g_choice.go_back();
    else g_choice.choose(stage);
    mission::set_game_speed(m);
    constexpr uint32_t kMilliseconds = 3000;
    const auto steps = int32_t(kMilliseconds * parts::kStepsPerPulse / engine()->pulse_duration);
    if (wish == Wish::Back) show_line(kSpeedLine, "YOUR OWN SPEED", steps);
    else show_line(kSpeedLine, parts::Name("SPEED %d OF %d", stage_number(stage), int32_t(kStages.size())), steps);
}
int32_t chosen_speed(int32_t slider) { return game::the()->alone ? g_choice.speed(slider) : slider; }

// ---- keys
std::optional<Wish> wish_of(uint32_t key, uint32_t flags) {
    if (flags & (hgn::platform::kWithControl | hgn::platform::kWithAlt | hgn::platform::kWithWindows)) return std::nullopt; // with Control the letters are for the cheats
    switch (key) {
    case 0x13: case 'P': return flags & hgn::platform::kWithShift ? std::nullopt : std::optional(Wish::Pause); // 0x13: the key Pause
    case 0x6b: case 0xbb: return Wish::Faster;    // number pad, main block
    case 0x6d: case 0xbd: return Wish::Slower;
    case 0x08: return Wish::Back;
    default: return std::nullopt;
    }
}
bool on_key(uint32_t key, uint32_t flags, bool down) {
    if (!down || !game::the()->alone) return false;
    const std::optional<Wish> wish = wish_of(key, flags);
    if (!wish) return false;
    if (hgn::platform::key_repeats()) return true;
    if (*wish != Wish::Pause) change_speed(running::mission(), *wish);
    else if (is_paused()) end_pause();
    else begin_pause();
    return true;
}
} // namespace

void install() {
    is_installed = true;
    running::pace_key = &on_key;
    running::stands_still = &stands_still;
    running::chosen_speed = &chosen_speed;
    running::mission_ends = &forget_pause;
}
} // namespace hgn::play::pace_keys
