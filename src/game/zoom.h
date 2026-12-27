#pragma once
// The enlarged city. The game goes on drawing its whole picture; the window shows an enlarged part of the city with the panels in their
// usual size over it. For that the window needs apart what the game draws on top of each other.
#include "game/scene.h"
#include <vector>

namespace hgn::platform { struct Frame; }
namespace hgn::game {
struct Cutout {                                   // something that lies over the city, without the city around it
    enum class Kind : uint8_t { Panel, Label, Menu, MouseText }; // Panel: takes the mouse. Label: only text
    Kind kind = Kind::Panel;
    Area area;                                    // of the picture that it covers
    std::vector<uint16_t> city;                   // what is behind all of this area, RGB565
    Area drawn;                                   // the part of the area that has pixels
    std::vector<uint32_t> pixels;                 // of `drawn`: R, G, B, A in memory; A is 0 or 255
    Spot from;                                    // Menu: its middle. MouseText: the mouse
    bool operator==(const Cutout&) const = default;
};
struct Layers {
    bool valid = false;                           // else the picture shows no mission, or nobody wanted them
    std::vector<Cutout> cutouts;                  // from the back to the front
    bool operator==(const Layers&) const = default;
};

namespace zoom {
constexpr int kMenuReach = 47;                    // from the middle of the command menu to the outer edge of its icons
constexpr int kBorder = 4;                        // thickness of the strips that scroll the map

void install();                                   // before the drawing is hooked up in play::extras
void want_layers(bool);                           // any thread; from the next picture on
void show_part(const Area&);                      // any thread: the part of the picture that the window shows, for the frame on the mini map
const Layers& finish(const platform::Frame&);     // thread of the game: belongs to this picture, which has just been drawn
void describe(Scene&);

// ---- without the game, for tests
bool belongs(uint8_t part, bool is_city, int border_direction, bool inside); // whether the mouse is on a region; border_direction -1: no strip
enum class Cut { Changed, ChangedOrBlack, All };  // which pixels belong to it
void cut(Cutout&, const uint16_t* before, const uint16_t* after, int stride, Cut); // both of the area
int push_inside(int place, int reach, int size);  // how far something has to go so that it does not leave 0..size
} // namespace zoom
} // namespace hgn::game
