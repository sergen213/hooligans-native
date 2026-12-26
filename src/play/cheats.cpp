#include "play/cheats.h"
#include "base/text.h"
#include "logic/match_setup.h"
#include "play/loading.h"
#include "play/panels.h"
#include "play/parts.h"
#include <cstdlib>

namespace hgn::play::cheats {
using namespace parts;
namespace {
enum Word : int32_t { kMoney, kGang, kArmy, kHeal, kArmour, kDope, kKill, kWeapons, kKnockOut, kGather, kPlayer1, kPlayer2, kPlayer3, kWin, kLose, kNextSpeech, kRepeatSpeech, kFirstSpeech, kWords };
const char* word_of(int32_t i) { return guest::ref<Ptr<const char>[kWords]>(kProgram.at(0x52cc70))[i].get(); }

struct Man {
    const char* name;
    int32_t x, y, direction;
};
template <class Info = logic::UnitInfo> Info& add(const Man& m, int32_t x, int32_t y) {
    constexpr port::Original<addr(const char*, int32_t, int32_t, int32_t, int32_t, int32_t)> create{"hooligans", 0x433e76, port::Convention::Cdecl};
    return guest::ref<Info>(create(Name(m.name), x + m.x, y + m.y, 0, m.direction, files()->player));
}
void add_gang(int32_t x, int32_t y) {
    constexpr Man kMen[] = {{"UnitLeader", 0, 0, 0}, {"UnitBulch", -1, -1, 7}, {"UnitBiker", -1, 0, 6}, {"UnitRat", -1, 1, 5}, {"UnitRaver", 0, 1, 4}, {"UnitHooligan", 1, 1, 3}, {"UnitRat", 1, 0, 2},
        {"UnitRaver", 1, -1, 1}, {"UnitHooligan", 0, -1, 0}};
    for (const Man& m : kMen) add(m, x, y);
}
void add_army(int32_t x, int32_t y) {
    add<logic::LeaderInfo>({"UnitLeader", 0, 0, 0}, x, y).dope_doses = 50;
    constexpr Man kMen[] = {{"UnitBulch", -1, -1, 7}, {"UnitBiker", -1, -2, 4}, {"UnitBiker", -1, 0, 6}, {"UnitRat", -1, 1, 5}, {"UnitRaver", 0, 1, 4}, {"UnitHooligan", 1, 1, 3}, {"UnitHooligan", -1, 2, 0},
        {"UnitLeader", 0, 2, 2}, {"UnitRaver", 1, 2, 3}, {"UnitRat", 1, 0, 6}, {"UnitRaver", 1, -1, 1}, {"UnitHooligan", 0, -1, 0}, {"UnitBulch", 1, -2, 1}, {"UnitRat", 0, -2, 5}};
    for (const Man& m : kMen) add(m, x, y);
    constexpr Man kGirls[] = {{"UnitChick", -2, 0, 0}, {"UnitChick", -2, 2, 6}, {"UnitChick", -2, -2, 4}};
    for (int32_t i = 0; i < 3; ++i) add(kGirls[i], x, y).weapon = i; // the quality
    add({"UnitSuit", 2, 0, 0}, x, y).ammo = 5;
    add({"UnitSuit", 2, 2, 2}, x, y).ammo = 1;
    add({"UnitSuit", 2, -2, 4}, x, y).ammo = 0;
}
void gather(int32_t x, int32_t y) {               // the selected men, on the free cells around the mouse
    constexpr port::Original<bool(ThingInfo*, int32_t, int32_t, int32_t, uint32_t)> move{"hooligans", 0x433e70, port::Convention::Cdecl};
    const XIIINode* n = panels::selected()->first.get();
    if (!n) return;
    for (int32_t ring = 0; ring < 100; ++ring)
        for (int32_t j = -ring; j <= ring; ++j)
            for (int32_t i = -ring; i <= ring; ++i) {
                if (std::abs(i) != ring && std::abs(j) != ring) continue;
                ThingInfo* const t = panels::thing_of(n)->info.get();
                if (!loading::is_free(files(), uint32_t(x + i), uint32_t(y + j))) continue;
                move(t, x + i, y + j, t->z, t->direction);
                n = n->next.get();
                if (!n) return;
            }
}
template <class F> void each_selected(F f) {
    for (const XIIINode* n = panels::selected()->first.get(); n; n = n->next.get()) f(static_cast<logic::UnitInfo&>(*panels::thing_of(n)->info));
}
} // namespace

void on_populate(Cheats* c) { c->speech = 0; }
void type(Cheats* c, int32_t letter) {
    if (letter < 'A' || letter > 'Z') return;
    size_t length = std::strlen(c->typed);
    if (length >= sizeof c->typed - 1) {
        std::memmove(c->typed, c->typed + 1, length);
        --length;
    }
    c->typed[length++] = char(letter);
    c->typed[length] = 0;
    for (int32_t i = 0; i < kWords; ++i) {
        const size_t n = std::strlen(word_of(i));
        if (length < n || base::compare_text(c->typed + length - n, word_of(i))) continue;
        use(c, i);
        c->typed[0] = 0;
        return;
    }
}
void use(Cheats* c, int32_t word) {
    if (!c->allowed) return;
    const auto* const mouse = variable<XIIISprite>(0x5451c8).get();
    const Point corner = view()->port->place;
    const int32_t x = (mouse->left + corner.x) / 20, y = (mouse->top + corner.y) / 10;
    clear(c);
    print(c, "Cheat %s", word_of(word));
    if (XIIINode* const sound = the_mission()->sounds->add_loaded(word_of(word))) static_cast<XIIIMediaNode*>(sound)->play(c);
    switch (word) {
    case kMoney: logic::set_param_by_cheat(files()->player, 1, 454338); break;
    case kGang: add_gang(x, y); break;
    case kArmy: add_army(x, y); break;
    case kHeal: each_selected([](logic::UnitInfo& u) { u.health = u.consciousness = 1; }); break;
    case kArmour: each_selected([](logic::UnitInfo& u) { u.armour = 1; }); break;
    case kDope: each_selected([](logic::UnitInfo& u) { u.dope = 1; }); break;
    case kKill: each_selected([](logic::UnitInfo& u) { u.health = u.consciousness = 0; }); break;
    case kWeapons: each_selected([](logic::UnitInfo& u) { u.weapon = 3, u.ammo = 100; }); break;
    case kKnockOut: each_selected([](logic::UnitInfo& u) { u.stamina = u.consciousness = 0; }); break;
    case kGather: gather(x, y); break;
    case kPlayer1: case kPlayer2: case kPlayer3: files()->player = word - kPlayer1 + 1; break;
    case kWin: case kLose: logic::set_param_by_cheat(1, 14, word == kWin); break;
    case kNextSpeech:
        if (++c->speech > 17) c->speech = 0;
        [[fallthrough]];
    case kRepeatSpeech: panels::show_speech(panels::extension(), c->speech); break;
    case kFirstSpeech: c->speech = 0; break;
    default: break;
    }
}
} // namespace hgn::play::cheats
