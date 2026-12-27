#pragma once
// Who is taken by a click with the left button. In the original only somebody under the pointer; with the setting easy_selection also a
// person beside it.
#include "play/world.h"
#include <array>
#include <cstdlib>
#include <span>
#include <vector>

namespace hgn::play::picking {
// ---- the choice, without the game
struct Candidate {
    Point middle;                                 // where he is drawn
    bool is_own;
    int32_t depth;                                // larger is farther in front
    int32_t number = 0;                           // of the thing
    addr thing = 0;                               // only compared: he may be gone
    bool operator==(const Candidate& c) const { return middle.x == c.middle.x && middle.y == c.middle.y && is_own == c.is_own && depth == c.depth && thing == c.thing; }
};
// The nearest one that is at most this far away; at the same distance the own one, then the one in front. -1: nobody.
int32_t nearest(std::span<const Candidate>, Point pointer, float reach);
// A click ends where it began. Else the player drew a rectangle, or wanted to.
bool is_rectangle(Point down, Point up);          // for the game, on the map: also when only the map moved
bool is_still(Point down, Point up);              // the mouse, on the screen

struct Chosen {                                   // somebody who may be gone by now
    int32_t number = 0;                           // 0: nobody
    addr thing = 0;
    bool operator==(const Chosen&) const = default;
};
// Where people were drawn in one picture, and who was marked in it. All places are on the map.
struct Places {
    uint32_t number = 0;
    Point view{};                                 // the left upper corner of the picture
    std::vector<Candidate> people;
    Point pointer{};                              // for this place of the mouse
    Chosen marked;                                // this one was chosen
    bool has_answer = false;
};
// The one who was marked while the mouse was there. The mouse may have moved since, or an enlarged city under it: then the marked one if he is
// still near enough, because the player sees the mark, and else the nearest.
Chosen choose(const Places&, Point pointer, float reach);
// The window shows a picture later than the game draws it, and the game hears of a click up to one step later: 83 milliseconds, twice that at
// the slowest speed. With a picture every 4 milliseconds these are 42, and two more that wait for the window.
class History {
public:
    static constexpr size_t kLength = 64;
    Places& begin();                              // to be filled: empty, but with its old memory
    // It becomes the newest one, with a new number if something was drawn elsewhere. is_mark_drawn: the mark is a part of the picture.
    void keep(bool is_mark_drawn);
    const Places* newest() const { return count_ ? &all_[newest_] : nullptr; }
    const Places* find(uint32_t number) const;    // the newest one if this one is not known any more
    void forget() { count_ = 0; }                 // the numbers go on
private:
    std::array<Places, kLength> all_;
    size_t newest_ = 0, count_ = 0;
    uint32_t number_ = 0;
};

// ---- in a mission
inline float reach = 16;                          // pixels of the game from the pointer to the middle of a person
void install();                                   // clicks beside people take them
void begin_picture(bool is_mark_drawn);           // the things are drawn next
const Thing* marked();                            // whom a click would take, in the picture that is being drawn. Null as well when it is for a panel, a menu or a building
uint32_t places();                                // number of the places in the last picture. It stays the same while nobody is drawn elsewhere; 0: none
void forget();                                    // the things of a mission are destroyed

struct Area { int32_t left, top, width, height; }; // of a picture, relative to the place of its sprite; the width is 0 without one
Area area_of(const Frame*);
bool can_be_taken(const Thing*);                  // people and vehicles that live and are seen
template <class F> void each_near(int32_t x, int32_t y, int32_t reach_x, int32_t reach_y, F f) { // f(const Thing*) for those near a place in the layer
    const ThingArray& all = *the_mission()->things;
    for (int32_t i = 0; i < all.count; ++i)
        if (const Thing* const t = all.find(i); t && t->shown && t->sprite && std::abs(t->sprite->left - x) <= reach_x && std::abs(t->sprite->top - y) <= reach_y && can_be_taken(t)) f(t);
}
inline constexpr int32_t kLargest = 250;          // no vehicle reaches farther from its place
} // namespace hgn::play::picking
