#pragma once
// The names of the commands beside the icons of the menu that the right mouse button opens (docs/plans/action-names.md). Only extras.h calls
// after_sprite() and forget().
#include "play/popup.h"
#include <span>
#include <vector>

namespace hgn::play::action_names {
// ---- words and places, without the game
enum class Target { Ground, Person, Vehicle, Building, Object };
const char* word(Command, Target);                // the words of the manual, spelled as there

struct Box {
    int32_t left = 0, top = 0, width = 0, height = 0;
    bool operator==(const Box&) const = default;
};
struct Wanted {
    int32_t icon;                                 // in the list of icons; -1: the name of the whole menu
    int32_t width;
};
// Where the names go: outside of the icon that they belong to, that of the icon in the middle below all. At the borders of the view they move
// to the nearest free place. They lie inside of the view, and neither on an icon nor on each other. The width is 0 where no place is left, and
// for an icon that cannot be pointed at inside of the view: its name would seem to belong to another one.
std::vector<Box> place_names(Point middle, std::span<const Point> icons, std::span<const Wanted>, int32_t height, const Box& view);

// ---- in a mission
inline Box (*view)(Point middle) = nullptr;       // the part of the picture that the player sees around this menu, if it is not all
void install();
void after_sprite(const XIIISprite*);             // it has just been drawn
Box area();                                       // of all names that are about to be drawn; the width is 0 without one
void forget();                                    // the mission ends
} // namespace hgn::play::action_names
