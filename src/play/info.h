#pragma once
// The info panel: what is selected, the house that was clicked, and the inside of a shop with all that can be bought there.
#include "play/panels.h"
#include "ui/scroll_bar.h"

namespace hgn::play {
#pragma pack(push, 1)
// ---- pictures and buttons in the panel
struct UnitIcon : XIIISprite {                    // HGInfoIcon: one man with his health
    Ptr<Thing> thing;
    Ptr<XIIISprite> health;
    Ptr<XIIIPage> grade, cup, arrest, flirt;      // grade: of the weapon
    int32_t shown_grade;
    bool has_cup, is_arrested, can_flirt;
    bool marks_selected;                          // the men are inside a house, and only some are selected
};
static_assert(offsetof(UnitIcon, shown_grade) == 0xd4 && sizeof(UnitIcon) == 0xdc);
struct GroupIcon : XIIISprite {                   // HGInfoMultiIcon: all selected men of a kind
    int32_t kind, shown_selected, shown_count;
    bool counts_selected;
    Ptr<XIIIPage> numbers, cup;
    Ptr<XIIIList> men;
    bool has_cup;
};
static_assert(offsetof(GroupIcon, men) == 0xd1 && sizeof(GroupIcon) == 0xd6);
struct Face : XIIISprite {                        // HGInfoScrollFace
    Ptr<Thing> thing;
    bool is_selected;
};
static_assert(sizeof(Face) == 0xc1);
struct ScrollFacesButton : XIIIButton { bool forward, moved; }; // HGInfoScroll
static_assert(sizeof(ScrollFacesButton) == 0x142);
struct HouseIcon : XIIIButton {                   // HGBuildingIcon: a click shows the inside
    static constexpr int32_t kKinds = 17;
    uint32_t unused;
    Ptr<XIIISprite> health;
    Ptr<Thing> thing;
    bool unknown_14c, unknown_14d;                // both cleared when the house icon is created; their meanings are not established
    Ptr<Ptr<Sequence>> pictures;                  // usual ones, then those under the mouse
    Ptr<Ptr<XIIIMediaNode>> sounds;
    Ptr<XIIIMediaNode> sound;
};
static_assert(offsetof(HouseIcon, pictures) == 0x14e && sizeof(HouseIcon) == 0x15a);
struct UnitPose : XIIISprite {                    // HGInfoPose
    static constexpr int32_t kPoses = 22;
    Ptr<Ptr<Sequence>> pictures;
};
static_assert(sizeof(UnitPose) == 0xc0);
struct StatBar : XIIISprite {                     // HGInfoStatBar
    Ptr<const char> file;                         // picture with the name of the value
    int32_t stat;
    Ptr<Thing> thing;
    Ptr<XIIISprite> label;
};
static_assert(sizeof(StatBar) == 0xcc);
struct HealthBar : XIIISprite {                   // HGInfoHealthBar
    Ptr<Thing> thing;
    float shown;
};
static_assert(sizeof(HealthBar) == 0xc4);
struct GradeButton : XIIIButton { int32_t grade; }; // HGInfoSelectWeaponLevel
struct RoundBell : XIIIButton { Ptr<XIIIMediaNode> sound; }; // HGPubRoundBell
static_assert(sizeof(GradeButton) == 0x144 && sizeof(RoundBell) == 0x144);
struct PubIcon : XIIIButton {                     // HGPubIcon: men who wait in a pub
    int32_t kind;
    Ptr<XIIIPage> number;
    int32_t shown;
};
static_assert(sizeof(PubIcon) == 0x14c);
struct BeerSlider : XIIIScrollBar {               // HGBeerSlider: how much the round costs
    int32_t beers;                                // in steps of 50
    Ptr<RoundBell> bell;
};
static_assert(offsetof(BeerSlider, beers) == 0x165 && sizeof(BeerSlider) == 0x16d);
struct DopeButton : XIIIButton {                  // HGInfoDopeButton
    int32_t doses;
    Ptr<XIIIPage> number;
};
static_assert(sizeof(DopeButton) == 0x148);
struct SexInside;
struct GirlScrollButton : XIIIButton {            // HGChickScroll
    int32_t step;
    Ptr<SexInside> inside;
};
static_assert(sizeof(GirlScrollButton) == 0x148);

// ---- what the panel can show
// Each is made of parts that share one base at the end, with the thing and the virtual functions. A part finds the base through its table.
struct InfoPage {                                 // HGInfoFiller
    static constexpr std::string_view kType = ".?AVHGInfoFiller@@";
    enum Slot : uint32_t { kCreate, kRefresh, kStep };
    addr table;
    Ptr<Thing> thing;
};
struct InfoPart { addr bases; };
struct SelectionPart : InfoPart {                 // HGInfoSelection: icons of the men
    static constexpr int32_t kIcons = 16, kGroups = 9;
    int32_t most;                                 // more men are shown as groups
    bool shows_inside;                            // the men in the house, not the selected ones
    bool can_be_unit;                             // a single man is shown with all his values
};
struct ScrollPart : InfoPart {                    // HGInfoScrollSelection: three faces, the one in the middle is the customer
    static constexpr std::string_view kType = ".?AVHGInfoScrollSelection@@";
    int32_t place;
    Ptr<Thing> thing;
    Ptr<XIIIList> men;
};
struct UnitPart : InfoPart { Ptr<Thing> thing; }; // HGInfoUnitData: name, health, damage and armour
struct HousePart : InfoPart {                     // HGInfoBuildingInternals
    static constexpr std::string_view kType = ".?AVHGInfoBuildingInternals@@";
};

struct SelectionPage : SelectionPart { InfoPage base; }; // also HGInfoBuildingDetails, HGInfoPubDetails and HGInfoVehicleDetails
static_assert(offsetof(SelectionPage, base) == 10);
struct ScrollPage : ScrollPart { int32_t moved; InfoPage base; }; // moved: of the base, for the compiler; always 0
static_assert(offsetof(ScrollPage, base) == 20);
struct UnitPage : UnitPart { int32_t moved; InfoPage base; };
static_assert(offsetof(UnitPage, base) == 12);
struct HousePage : HousePart { InfoPage base; };
struct UnitDetails : InfoPage {                   // HGInfoUnitDetails
    static constexpr int32_t kStats = 8;
    Ptr<UnitPose> pose;
    Ptr<XIIISprite> class_label, weapon_label, attack_label, name_label, weapon_name;
    Ptr<XIIIPage> name, attack;
    uint32_t unused28;
    Ptr<XIIIPage> ammo, doses;
    Ptr<StatBar> stats[kStats];
    Ptr<XIIISprite> face, weapon;
    uint32_t unused5c;
    Ptr<XIIISprite> dope;
};
static_assert(offsetof(UnitDetails, stats) == 0x34 && sizeof(UnitDetails) == 0x64);
struct WeaponShopDetails : SelectionPart {        // HGInfoWeaponDetails
    Ptr<GradeButton> grades[4];
    Ptr<XIIIButton> upgrade;
    Ptr<XIIIPage> label, cost;
    InfoPage base;
};
static_assert(offsetof(WeaponShopDetails, base) == 38);
struct PartyDetails : SelectionPart {             // HGInfoDopeDetails, HGInfoSexDetails
    Ptr<XIIIButton> button;
    Ptr<XIIIPage> cost;
    InfoPage base;
};
static_assert(offsetof(PartyDetails, base) == 18);
struct ShackDetails : SelectionPart {             // HGInfoShackDetails
    Ptr<GradeButton> grades[4];
    Ptr<XIIIButton> grab;
    Ptr<XIIIPage> pictures[4][3], numbers[4];     // four kinds of goods; pictures for the grade
    Ptr<XIIISprite> label, health;
    int32_t unknown_66;                           // cleared when the shack page is created, distinct from the stock counts in ShackInfo
    bool unused;
    InfoPage base;
};
static_assert(offsetof(ShackDetails, base) == 107);
struct PubInside : HousePart {                    // HGInfoPubInternals
    Ptr<XIIISprite> face;
    Ptr<XIIIButton> buy;
    Ptr<PubIcon> icons[5];
    Ptr<BeerSlider> slider;
    Ptr<RoundBell> bell;
    Ptr<XIIISprite> none_label, beer_label, round_label, attack_label, armour_label, special_label, special;
    Ptr<XIIIPage> attack, armour, cost, beer_cost;
    int32_t chosen;                               // kind of man, -1: none
    int32_t moved;
    InfoPage base;
};
static_assert(offsetof(PubInside, chosen) == 0x54 && offsetof(PubInside, base) == 92);
struct WeaponInside : HousePart {                 // HGInfoWeaponInternals
    ScrollPart scroll;
    UnitPart unit;
    Ptr<XIIIButton> buy, buy_ammo;
    Ptr<XIIISprite> ammo_label, grade_label, ammo_count_label, attack_label, health_label, consciousness_label, grade;
    uint32_t unused40;
    Ptr<XIIIPage> unused_pages[3], ammo, health, consciousness, cost, ammo_cost;
    Ptr<XIIISprite> weapon;
    int32_t shown_grade;
    Ptr<Thing> customer;
    Ptr<XIIIList> men;
    int32_t moved;
    InfoPage base;
};
static_assert(offsetof(WeaponInside, unit) == 0x14 && offsetof(WeaponInside, weapon) == 0x64 && offsetof(WeaponInside, base) == 120);
struct DopeInside : HousePart {                   // HGInfoDopeInternals
    ScrollPart scroll;
    UnitPart unit;
    Ptr<DopeButton> amounts[3];
    Ptr<XIIISprite> amount_label, doses_label, most_label;
    Ptr<XIIIPage> doses, cost;
    Ptr<XIIIButton> buy;
    Ptr<XIIISprite> picture;
    Ptr<Thing> customer;
    Ptr<XIIIList> leaders;
    Ptr<DopeButton> chosen;
    int32_t shown_doses;
    int32_t moved;
    InfoPage base;
};
static_assert(offsetof(DopeInside, chosen) == 0x4c && offsetof(DopeInside, base) == 88);
struct SexInside : HousePart {                    // HGInfoSexInternals
    static constexpr int32_t kGirls = 3, kStats = 6;
    ScrollPart scroll;
    Ptr<XIIIButton> back;
    Ptr<XIIISprite> girls[kGirls];
    Ptr<XIIIButton> hire, visit;
    Ptr<Thing> customer;
    Ptr<XIIIList> men;
    Ptr<StatBar> stats[kStats];
    Ptr<XIIISprite> quality_label, flirts_label, endurance_label;
    Ptr<XIIIPage> visit_cost, hire_cost, quality, flirts, endurance;
    int32_t girl;
    Ptr<GirlScrollButton> previous, next;
    int32_t moved;
    InfoPage base;
};
static_assert(offsetof(SexInside, girl) == 0x6c && offsetof(SexInside, base) == 124);
struct HotelInside : HousePart {                  // HGInfoSuitInternals
    Ptr<XIIIButton> back;
    Ptr<XIIISprite> picture, man, case_picture, label;
    Ptr<XIIIPage> cost, number;
    Ptr<XIIIButton> recruit;
    InfoPage base;
};
static_assert(offsetof(HotelInside, base) == 36);

struct InfoPanel : Panel {                        // HGInfoPanel
    static constexpr int32_t kUnits = 13, kLeaders = 10, kGirls = 3, kGrades = 4, kMeter = 11;
    using Pictures = Ptr<Ptr<Sequence>>;
    Ptr<XIIICell> title;                          // empty, over the upper border
    uint32_t unused99;
    Ptr<InfoPage> filler;
    Ptr<SelectionPage> selection;
    Ptr<ScrollPage> scroll;
    Ptr<UnitDetails> unit;
    Ptr<SelectionPage> house, pub;
    Ptr<WeaponShopDetails> weapon_shop;
    Ptr<ShackDetails> shack;
    Ptr<PartyDetails> dope_house, sex_house;
    Ptr<SelectionPage> vehicle;
    Ptr<HousePage> house_inside;
    Ptr<PubInside> pub_inside;
    Ptr<WeaponInside> weapon_inside;
    Ptr<DopeInside> dope_inside;
    Ptr<SexInside> sex_inside;
    Ptr<HotelInside> hotel_inside;
    Ptr<UnitPage> unit_data;
    Ptr<InfoPage> page;                           // the one that is shown
    Ptr<Thing> chosen;                            // house that was clicked
    uint32_t unused_ed;
    int32_t horizontal_count, vertical_count;
    Pictures faces, leader_faces, girl_faces;     // usual ones, then those of the selected
    Pictures horizontal, vertical;                // meters from empty to full
    Pictures weapons;
    uint32_t unused111;
    bool has_changed;
};
static_assert(offsetof(InfoPanel, page) == 0xe5 && offsetof(InfoPanel, weapons) == 0x10d && sizeof(InfoPanel) == 0x116);
#pragma pack(pop)

namespace info_panel {
inline InfoPanel* panel() { return variable<InfoPanel>(0x5451d8).get(); }
Thing* shown_thing(const InfoPanel*);             // of the page that is shown
template <class Whole> Whole* whole(InfoPage* p) { return guest::ptr<Whole>(guest::to_guest(p) - uint32_t(offsetof(Whole, base))); }
inline InfoPage* base_of(const InfoPart* p) { return p ? guest::ptr<InfoPage>(guest::to_guest(p) + uint32_t(guest::ref<int32_t>(p->bases + 4))) : nullptr; }

InfoPanel* construct(InfoPanel*, Panel* opens);
void on_populate(InfoPanel*);
void on_free(InfoPanel*);
void close(InfoPanel*);
void open(InfoPanel*);
void show(InfoPanel*, Thing* house, bool inside); // null: what is selected
void choose_page(InfoPanel*, Thing*, bool inside);
void refresh(InfoPanel*);
void do_select_frame(InfoPanel*);
Sequence* face_of(InfoPanel*, Thing*, bool is_selected);
Sequence* face_of_kind(InfoPanel*, int32_t kind, bool is_selected);
const char* weapon_name(InfoPanel*, int32_t kind, int32_t grade);

void put(InfoPage*, XIIINode*);                   // into the panel
void add_picture(XIIISprite* label, const char* file); // null: an empty one
void create_label(XIIISprite*, int32_t x, int32_t y, const char* file);
void show_picture(XIIISprite* label, int32_t);
void show_left_title(InfoPage*, const char* file); // null: none
void show_middle_title(InfoPage*, const char* file);
void show_right_title(InfoPage*, const char* file);
void create_filler(InfoPage*);
void create(InfoPage*);                           // any page

void on_populate_icon(UnitIcon*);
bool on_click_icon(UnitIcon*, Input*);
void set_thing(UnitIcon*, Thing*);
void do_select_frame_icon(UnitIcon*);
void set_marks_selected(UnitIcon*, bool);
void on_populate_group(GroupIcon*);
void on_free_group(GroupIcon*);
bool on_click_group(GroupIcon*, Input*);
void do_select_frame_group(GroupIcon*);
void begin_group(GroupIcon*, bool counts_selected);
void empty_group(GroupIcon*);
void add_to_group(GroupIcon*, Thing*);
void create_selection(SelectionPart*);
void refresh_selection(SelectionPart*);

void on_execute_scroll(ScrollFacesButton*);
void do_select_frame_scroll(ScrollFacesButton*);
void on_populate_face(Face*);
void set_face(Face*, Thing*);
void create_scroll(ScrollPart*);
void set_place(ScrollPart*, int32_t);
void refresh_scroll(ScrollPart*);
void place_scroll_buttons(InfoPage*, bool wide);

void on_execute_house(HouseIcon*);
void on_populate_house(HouseIcon*);
void set_house(HouseIcon*, Thing*);
void do_select_frame_house(HouseIcon*);
void create_house(SelectionPart*);
void refresh_house(SelectionPart*);
void create_pub(SelectionPart*);
void refresh_pub(SelectionPart*);
void refresh_vehicle(SelectionPart*);
void create_weapon_shop(WeaponShopDetails*);
void refresh_weapon_shop(WeaponShopDetails*);
void create_dope_house(PartyDetails*);
void refresh_dope_house(PartyDetails*);
void create_sex_house(PartyDetails*);
void refresh_sex_house(PartyDetails*);
void create_shack(ShackDetails*);
void refresh_shack(ShackDetails*);
void step_shack(ShackDetails*);
void on_execute_dope_all(XIIIButton*);
void on_execute_upgrade_all(XIIIButton*);
void on_execute_sex_all(XIIIButton*);
void on_execute_grab(XIIIButton*);
bool on_click_select_all(XIIIButton*, Input*);
bool on_click_grade(GradeButton*, Input*);

UnitPose* construct_pose(UnitPose*);
void destruct_pose(UnitPose*);
void on_populate_pose(UnitPose*);
void set_pose(UnitPose*, Thing*);
void on_populate_stat(StatBar*);
void do_select_frame_stat(StatBar*);
void set_stat(StatBar*, Thing*);
void create_unit(UnitDetails*);
void refresh_unit(UnitDetails*);
void step_unit(UnitDetails*);
void create_unit_data(UnitPart*);
void refresh_unit_data(UnitPart*);
void do_select_frame_health(HealthBar*);
void set_health(HealthBar*, Thing*);
} // namespace info_panel

namespace shops {                                 // their inside
void on_execute_back(XIIIButton*);
void create_house(InfoPage*);
void refresh_house(InfoPage*);

void create_pub(PubInside*);
void refresh_pub(PubInside*);
void choose_man(PubInside*, int32_t kind);
void on_populate_slider(BeerSlider*);
void do_select_frame_slider(BeerSlider*);
void set_beer_cost(BeerSlider*, int32_t cost, bool);
void on_populate_pub_icon(PubIcon*);
void do_select_frame_pub_icon(PubIcon*);
void on_execute_pub_icon(PubIcon*);
void on_populate_bell(RoundBell*);
void do_select_frame_bell(RoundBell*);
bool on_press_bell(RoundBell*, Input*);
bool on_press_buy(XIIIButton*, Input*);
void do_select_frame_buy(XIIIButton*);

void create_weapons(WeaponInside*);
void refresh_weapons(WeaponInside*);
void step_weapons(WeaponInside*);
bool on_press_buy_weapon(XIIIButton*, Input*);
bool on_press_buy_ammo(XIIIButton*, Input*);

void create_dope(DopeInside*);
void refresh_dope(DopeInside*);
void step_dope(DopeInside*);
void choose_doses(DopeInside*, DopeButton*);
int32_t chosen_doses(const DopeInside*);
int32_t doses_of(const DopeButton*);
void on_populate_dope_button(DopeButton*);
bool on_press_dope_button(DopeButton*, Input*);
bool on_press_buy_dope(XIIIButton*, Input*);

GirlScrollButton* construct_girl_button(GirlScrollButton*, SexInside*, int32_t step);
void on_execute_girl_button(GirlScrollButton*);
void create_sex(SexInside*);
void refresh_sex(SexInside*);
void scroll_girls(SexInside*, int32_t step);
bool on_press_hire(XIIIButton*, Input*);
bool on_press_visit(XIIIButton*, Input*);

void create_hotel(HotelInside*);
void refresh_hotel(HotelInside*);
bool on_press_recruit(XIIIButton*, Input*);
} // namespace shops
} // namespace hgn::play
