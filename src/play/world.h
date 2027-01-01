#pragma once
// What the player sees of a mission: the level that shows it, the things on the map with their pictures, and the files that belong to it.
#include "base/cell.h"
#include "base/resources.h"
#include "logic/units.h"
#include "play/space.h"
#include "play/tables.h"

namespace hgn::play {
struct Appearance;
struct Thing;
struct TileGraphic;
struct CleanPatch;
using logic::ThingInfo;
using logic::Move;

inline constexpr int32_t kCellWidth = 20, kCellHeight = 10; // of the simulation, in pixels
inline constexpr Point middle_of_cell(int32_t x, int32_t y) { return {x * kCellWidth + 10, y * kCellHeight + 5}; }

#pragma pack(push, 1)
// ---- files of the mission --------------------------------------------------------------------------------
struct TileMap : XIIIObject {                     // HGMap
    int32_t width, height;                        // in tiles
    Ptr<uint16_t> tiles;                          // by rows; 0: none

    uint16_t& at(int32_t x, int32_t y) const { return tiles.get()[y * width + x]; }
};
struct Tile : XIIIObject { Ptr<XIIIGraphicNode> graphic; }; // HGTile
struct TileSet : XIIIObjects {                    // HGTileSet
    XIIIGraphicNode* graphic(int32_t number) const { return number >= 0 && number < array.capacity ? static_cast<Tile*>(items()[number].get())->graphic.get() : nullptr; }
};
struct ResourceSet;
struct MissionFiles : XIIILevel {                 // HGLevel: also the screen that is shown while they are loaded
    static constexpr int32_t kPlayers = 8;
    int32_t player;                               // number of the one at this computer
    uint8_t unknown_98[4];
    Ptr<TileMap> map;
    Ptr<GoreResourceSet> gore;
    Ptr<SelectionResource> circles;
    Ptr<TileSet> tiles;
    Ptr<logic::KnowledgeMap> cells;               // of the simulation
    addr logic_data, mastermind_data;             // still packed
    addr bot_data[kPlayers];
    uint32_t logic_size, mastermind_size;
    uint32_t bot_sizes[kPlayers];
    Ptr<XIIIGraphicList> all_graphics;
    Ptr<XIIISortedList> all_sounds;
    Ptr<XIIIGraphicNode> minimap;
    int32_t player_count;
    Ptr<XIIIList> bots;                           // HBBotList
    Ptr<XIIIObject> mastermind;
    Ptr<const char> title;
    char file[260];
    uint32_t water_color;
    bool has_mastermind;
    int32_t unknown_225;
    int32_t start_x[kPlayers], start_y[kPlayers];
    int32_t start_parameter[kPlayers];            // third number on each player's start line in "level"; its meaning is not established
};
static_assert(offsetof(MissionFiles, map) == 0x9c && offsetof(MissionFiles, logic_size) == 0xd8 && offsetof(MissionFiles, all_graphics) == 0x100 && offsetof(MissionFiles, water_color) == 0x220);
static_assert(offsetof(MissionFiles, start_x) == 0x229 && offsetof(MissionFiles, start_y) == 0x249 && offsetof(MissionFiles, start_parameter) == 0x269);

// ---- layers ----------------------------------------------------------------------------------------------
struct Layer : XIIICell { Point corner, extent; }; // HGLayer: its place on the screen
static_assert(sizeof(Layer) == 0x78);
struct TileLayer : Layer {                        // HGTileLayer
    Ptr<TileGraphic> graphic;
    Ptr<TileMap> map;
};
static_assert(sizeof(TileLayer) == 0x80);

// Flags of a sprite in the thing layer, in XIIINode::flags.
namespace sprite_flag {
inline constexpr uint32_t kOwnDepth = 1u << 31;   // has numbers of its own for the order: an effect
inline constexpr uint32_t kAppearance = 1u << 30, kComposite = 1u << 29, kBase = 1u << 28, kInComposite = 1u << 27; // kBase: the thing of a composite
}
struct SpriteArray : base::Array { XIIISprite* operator[](int32_t i) const { return guest::ptr<XIIISprite>(guest::ref<addr>(data.value + uint32_t(i) * 4)); } };
struct Composite : XIIINode {                     // HGSortComposite: a car with everything that is drawn together with it
    static constexpr int32_t kColumns = 256;
    static constexpr int32_t kNoMinimum = INT32_MAX, kNoMaximum = INT32_MIN;
    SpriteArray sprites;
    Ptr<Thing> thing;
    uint32_t unknown_48, unknown_4c;
    int32_t min_x, min_y, max_x, max_y;           // of its ground, relative to the sprite
    int32_t first_column;                         // in cells
    int32_t back[kColumns];                       // the cell that is farthest back in each column

    bool has_ground() const { return min_x != kNoMinimum && min_y != kNoMinimum && max_x != kNoMaximum && max_y != kNoMaximum; }
};
static_assert(sizeof(Composite) == 0x464 && offsetof(Composite, min_x) == 0x50);
struct CompositeArray : base::Array { Composite* operator[](int32_t i) const { return guest::ptr<Composite>(guest::ref<addr>(data.value + uint32_t(i) * 4)); } };
struct ThingLayer : Layer {                       // HGThingLayer: draws from the back to the front
    static constexpr std::string_view kType = ".?AVHGThingLayer@@";
    Ptr<SpriteArray> sprites;                     // sprites and composites in this order
    Ptr<CompositeArray> composites;
    Ptr<SpriteArray> frames;                      // developers: rectangles around the things
    bool shows_frames;
};
static_assert(sizeof(ThingLayer) == 0x85);

// ---- things ----------------------------------------------------------------------------------------------
struct ViewThing : SpaceObject, base::Node {      // HGViewThing: the node is in the list of the view port while the thing is shown
    static constexpr std::string_view kType = ".?AVHGViewThing@@";
    enum Slot : uint32_t { kShow = kSpaceObjectSlots, kViewThingSlots };
    bool shown, seen;                             // seen: the view port has found it after it moved

    void show(bool on) { call(this, kShow, on); }
};
static_assert(sizeof(ViewThing) == 0x36);
struct Thing : ViewThing {                        // HGThing
    static constexpr std::string_view kType = ".?AVHGThing@@";
    Ptr<ThingInfo> info;                          // of the simulation
    Ptr<Appearance> sprite;
    Ptr<ThingResource> resource;
    Ptr<XIIIList> contents;                       // nodes with the things inside
    Ptr<Thing> container;
    bool covered;                                 // a building with something behind it is drawn half transparent
    Ptr<XIIINode> selection;                      // in the list of the selected
    int32_t action;                               // number of the last move
    int32_t beer_cost_or_customer_index;          // price of a round in a pub; other shops store the face position before clamping it
    int32_t layer;
    int32_t leader_place;                         // of the own leaders, from 1

    bool is_unit() const { return info->is_unit(); }
    bool is_leader() const { return call<bool>(info.get(), 28); }
    bool is_vehicle() const { return call<bool>(info.get(), 30); }
    bool is_building() const { return info->is_building(); }
    int32_t building_kind() const;                // 0: none
    bool is_object() const { return !is_unit() && !building_kind() && !is_vehicle(); }
    bool is_out_of_play() const;                  // a unit that is dead or gone
    const logic::UnitInfo& unit() const { return static_cast<const logic::UnitInfo&>(*info); }
    int32_t weapon() const { return is_unit() ? int32_t(unit().weapon) : 0; }
    int32_t ammo() const { return is_unit() ? int32_t(unit().ammo) : 0; }
};
static_assert(sizeof(Thing) == 0x5f && offsetof(Thing, info) == 0x36 && offsetof(Thing, beer_cost_or_customer_index) == 0x53);

struct Appearance : XIIISprite {                  // HGAppearance
    static constexpr std::string_view kType = ".?AVHGAppearance@@";
    Ptr<Thing> thing;
    Ptr<ThingResource> resource;
    uint32_t unknown_c4;                          // cleared with the mark, shadow and sound when the sprite is created
    Ptr<XIIISprite> mark, shadow;                 // mark: the circle of a selected unit
    float step_x, step_y, exact_x, exact_y;
    bool hovered, mouse_inside;
    Ptr<XIIIMediaNode> sound;
};
static_assert(sizeof(Appearance) == 0xe6);

struct GoreMap : SpaceNode {};                    // HGGoreMap: the size of the map is that of its root
struct ViewPort : SpaceObject { base::List things; }; // HGViewPort: the part of the map on the screen and the things in it
static_assert(sizeof(ViewPort) == 0x40);
struct View : SpaceNode { Ptr<ViewPort> port; };  // HGView: all things of the map by their place
static_assert(sizeof(View) == 0x30);

struct ThingArray : base::Array { Thing* find(int32_t number) const { return number >= 0 && number < count ? guest::ptr<Thing>(guest::ref<addr>(data.value + uint32_t(number) * 4)) : nullptr; } };
struct MissionLevel : XIIILevel {                 // HGHooliganzLevel
    enum Slot : uint32_t {
        kEmpty = kXIIILevelSlots, kStartScroll, kStopScroll, kLookAt, kClickGround, kClickThing, kHover, kSelectRectangle, kKey, kSetMoney, kSlot168, kShowsShadows, kShowsGore, kVolume, kScrollSpeed,
        kGameSpeed, kSlot174, kMissionLevelSlots
    };
    enum Scroll : int32_t { kToLeft, kToRight, kUp, kDown }; // the first four bits of `scrolls`; the keys have the others
    Ptr<XIIIObject> unknown_94, unknown_98;
    uint8_t scrolls;                              // bits: 4 for the border of the screen, 4 for the keys
    Ptr<XIIISprite> selector;
    int32_t step;
    int32_t money;
    Ptr<GoreMap> gore;
    Ptr<ThingArray> things;                       // by their numbers
    Ptr<base::List> buildings;                    // data nodes with a Building: for things that are drawn half transparent
    uint32_t unknown_b5;
    Ptr<base::List> effects;                      // HGEffects, which is a HGEffectManager
};
static_assert(sizeof(MissionLevel) == 0xbd && offsetof(MissionLevel, things) == 0xad && MissionLevel::kMissionLevelSlots == 175);
struct Building : SpaceObject { Ptr<Thing> thing; }; // HGBuilding: finds out whether somebody stands behind it
static_assert(sizeof(Building) == 0x28);
#pragma pack(pop)

// ---- variables of the program ----------------------------------------------------------------------------
template <class T> Ptr<T>& variable(addr at) { return guest::ref<Ptr<T>>(kProgram.at(at)); }
inline MissionLevel* the_mission() { return variable<MissionLevel>(0x5460a8).get(); }
inline MissionFiles* files() { return variable<MissionFiles>(0x5460ac).get(); }
inline Point& window_corner() { return guest::ref<Point>(kProgram.at(0x5460b0)); } // of the map on the screen
inline Point& window_size() { return guest::ref<Point>(kProgram.at(0x5460a0)); }
inline Ptr<XIIICell>& desktop() { return variable<XIIICell>(0x5460b8); }
inline Ptr<TileLayer>& tile_layer() { return variable<TileLayer>(0x5460bc); }
inline Ptr<ThingLayer>& thing_layer() { return variable<ThingLayer>(0x5460c0); }
inline ThingLayer* the_thing_layer() { return variable<ThingLayer>(0x546248).get(); } // the same one, set by its constructor
inline Ptr<Layer>& projectile_layer() { return variable<Layer>(0x5460c4); }
inline Ptr<View>& view() { return variable<View>(0x5460e0); }
inline Ptr<ViewPort>& shown_part() { return variable<ViewPort>(0x546238); }
inline const char* program_text(addr at) { return guest::ptr<const char>(kProgram.at(at)); }

// ---- functions -------------------------------------------------------------------------------------------
enum Command : int32_t {                          // of the menu that pops up over a thing, and of the mouse
    kSelect = 1, kGoTo, kAttack, kThrowBrick, kLoot, kLootInside, kShoot, kChant, kGetDope, kFlirt, kBomb, kMolotov, kHijack, kPush, kPushBack, kBurgle, kRave, kGoBerserk, kEnter, kLeave,
    kAddToGroup, kRunOver, kThrowTurret
};
namespace thing {
Thing* construct(Thing*, ThingInfo*, ThingResource*);
void destruct(Thing*);
void on_free(Thing*);
void create_sprite(Thing*);
void show(Thing*, bool on);
void set_shown(Thing*, bool on);                  // only the flag and the list of the view port
void move_to(Thing*, int32_t left, int32_t top, int32_t width, int32_t height); // of all its pictures
void act(Thing*, int32_t x, int32_t y, uint32_t direction, Move* action); // begins an action that ends at this place
void set_covered(Thing*, bool);
void set_container(Thing*, Thing* container);
void set_selected(Thing*, bool);
void add_content(Thing*, Thing* content);
void remove_content(Thing*, Thing* content);
uint32_t group_of(Thing*);                         // number of the leader's group, 0: none
int32_t building_kind(const Thing*);
bool is_hard_core(const Thing*);
bool has_guests(const Thing*);                    // somebody is inside, not only the owner of the shop
Thing* driver(const Thing*);
uint32_t color(const Thing*);                     // number of the player whose colours it has; 1 for a building that is covered
const char* resource_name(const Thing*);
const char* name(const Thing*);
Command usual_command(const Thing*);              // 0: none
bool can_do(const Thing*, Command);               // as somebody who gets an order
bool can_be_target(const Thing*, Command);
bool draw(Thing*, XIIIGraphicNode* map, float scale, int32_t axis_x, int32_t axis_y);
} // namespace thing

namespace view_port {
bool see(ViewPort*, SpaceObject*);
void insert(View*, Thing*);
void show_window(View*, int32_t left, int32_t top, int32_t width, int32_t height);
void scroll_by(View*, int32_t x, int32_t y);
void scroll_to(View*, int32_t x, int32_t y);
void middle(View*, int32_t* x, int32_t* y);
} // namespace view_port

namespace appearance {
// Setting repair_scenery: benches and houses now and then play an action without a picture. The old picture stays then, but after loading
// there is none, and in the original the thing is invisible.
inline bool repairs_scenery = false;
void on_populate(Appearance*);
void on_free(Appearance*);
bool on_click(Appearance*, Input*);
bool on_double_click(Appearance*, Input*);
bool on_mouse_down(Appearance*, Input*);
bool on_mouse_move(Appearance*, Input*);
bool on_mouse_enter(Appearance*, Input*);
bool on_mouse_leave(Appearance*, Input*);
void on_stop_motion(Appearance*);
void on_move(Appearance*);
void on_stop_sound(Appearance*, XIIIMediaNode*);
void place(Appearance*, int32_t x, int32_t y);    // with the mark and the shadow
void begin_motion(Appearance*, int32_t steps, float x, float y);
void show(Appearance*, bool on);
void show_shadow(Appearance*, bool on);
void set_mark(Appearance*, XIIISprite*);
void show_action(Appearance*, int32_t step, int32_t x, int32_t y, uint32_t direction, Move* action); // the action began so many steps ago
void select_picture(Appearance*, int32_t action, uint32_t direction, int32_t color);
void play_action_sound(Appearance*, int32_t action);
void move_sound(Appearance*, int32_t x, int32_t y);
void stop_sound(Appearance*);
Appearance* order_parts(Appearance*);             // mark, shadow and parts behind it in its cell
bool is_transparent(Appearance*, uint32_t x, int32_t y);
} // namespace appearance

namespace layers {
Layer* construct(Layer*, int32_t left, int32_t top, int32_t width, int32_t height);
ThingLayer* construct_things(ThingLayer*, int32_t left, int32_t top, int32_t width, int32_t height);
bool is_animating(const XIIIAnimator*);
base::Array* construct_sprites(base::Array*, bool owns);
base::Array* construct_composites(base::Array*);
base::Array* construct_frames(base::Array*, int32_t wanted, int32_t growth);
void clear_array(base::Array*);
void sort(base::Array&);
void on_populate(Layer*);
void set_size_in_tiles(Layer*, int32_t width, int32_t height);
bool scroll_by(Layer*, int32_t x, int32_t y);     // false: it stays where it is
bool scroll_to(Layer*, int32_t x, int32_t y);
void copy_to(Layer*, XIIIGraphicNode*);           // the pictures that are not half transparent
void on_populate_tiles(TileLayer*);
bool scroll_tiles_by(TileLayer*, int32_t x, int32_t y);
bool scroll_tiles_to(TileLayer*, int32_t x, int32_t y);
void set_map(TileLayer*, TileMap*);
void do_select_frame(Layer*);                     // projectiles that have come to an end go away
void on_populate_desktop(XIIICell*);              // the borders where the map begins to move
XIIISprite* add_border(XIIICell*, int32_t left, int32_t top, int32_t width, int32_t height, int32_t direction);

void on_free_things(ThingLayer*);
void do_select_frame_things(ThingLayer*);
void add_sprite(ThingLayer*, XIIISprite*);
void remove_sprite(ThingLayer*, XIIISprite*);
void add_thing(ThingLayer*, Thing*);
void remove_thing(ThingLayer*, Thing*);
void add_effect(ThingLayer*, base::List* effect);
void remove_effect(ThingLayer*, base::List* effect);
void order_composites(ThingLayer*);
void switch_frames(ThingLayer*);
void show_frames(ThingLayer*);
void measure(Composite*);
void destruct_composite(Composite*);
int32_t cells_in_front(const Composite*, const XIIISprite*); // how far the sprite is behind the building; 0: it is not behind it
int32_t cells_inside(const Composite*, const XIIISprite*);
int32_t compare_in_composite(const Ptr<XIIISprite>*, const Ptr<XIIISprite>*);
int32_t compare_composites(const Ptr<Composite>*, const Ptr<Composite>*);
int32_t compare_sprites(const Ptr<XIIISprite>*, const Ptr<XIIISprite>*);
int32_t compare_addresses(const addr*, const addr*); // of things in their order in memory
} // namespace layers

namespace mission {
MissionLevel* construct(MissionLevel*);
void on_populate(MissionLevel*);
void on_free(MissionLevel*);
void do_select_frame(MissionLevel*);
void scroll(MissionLevel*);                       // one step in the directions of the keys and the borders
void set_game_speed(MissionLevel*);               // gives the engine that of kGameSpeed
void do_clear(MissionLevel*);
void on_pause(MissionLevel*);
void on_resume(MissionLevel*);
void start_scroll(MissionLevel*, int32_t way);
void stop_scroll(MissionLevel*, int32_t way);
void look_at(MissionLevel*, int32_t x, int32_t y); // a place on the map in the middle of the screen
void move_view(MissionLevel*, int32_t x, int32_t y); // by so many pixels, which must stay on the map
// Ours: with in_parts a step only leaves here how far the view has to go until the next one. The original jumps there at once.
struct Way { bool in_parts = false; Point left{}; };
inline Way way;
inline void (*looks_at)(int32_t x, int32_t y) = nullptr; // ours: hears of each place that look_at() is asked for
void look_at_thing(MissionLevel*, Thing*);
void set_money(MissionLevel*, int32_t);
void create_selector(MissionLevel*, int32_t width, int32_t height);
XIIIGraphicNode* draw_screen(MissionLevel*);      // a picture of the map as it is on the screen
void add_thing(MissionLevel*, Thing*);
void add_projectile(MissionLevel*, int32_t from_x, int32_t from_y, int32_t to_x, int32_t to_y, int32_t kind);
void add_effect(MissionLevel*, int32_t x, int32_t y, uint32_t strength, int32_t kind);
Thing* find_thing(MissionLevel*, int32_t number);
void run_opponents();
XIIIGraphicList* graphic_source(MissionLevel*);
XIIISortedList* sound_source(MissionLevel*);
int32_t compare_things(const addr*, const addr*);
int32_t files_width();                            // of the map, in tiles
int32_t files_height();
Building* construct_building(Building*, Thing*);
bool see(Building*, SpaceObject*);                // true: the thing is behind the building
bool draw(Building*, XIIIGraphicNode* map, float scale, int32_t axis_x, int32_t axis_y);
void on_populate_selector(XIIISprite*);
bool on_selector_key_down(XIIISprite*, Input*);
bool on_selector_key_up(XIIISprite*, Input*);
void on_select(XIIISprite*, int32_t left, int32_t top, int32_t width, int32_t height);
} // namespace mission
} // namespace hgn::play
