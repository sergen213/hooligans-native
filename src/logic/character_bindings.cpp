// Where the functions of the different people, destructors and small functions of the virtual tables sit in Logix.dll.
#include "logic/bind.h"
#include "logic/buildings.h"
#include "logic/characters.h"
#include "logic/describe.h"
#include "logic/map.h"
#include "logic/match_setup.h"
#include "logic/things.h"
#include "logic/vehicles.h"
#include "logic/ways.h"
#include "logic/world.h"
#include "triggers/plan.h"
#include <cmath>
#include <numbers>
#include <vector>

namespace hgn::logic {
std::span<const port::Binding> character_bindings();
namespace {
// ---- units ----------------------------------------------------------------------------------------------
bool is_alive(const Thing* t) { return t->info->status & status::kAlive; }
bool has_plan(Unit* u) { return Action(u->plan.current().action) != Action::None; }
void take_brick(Unit* u) { u->info->status |= status::kHasBrick; }
int32_t patrol_step(HardCore* u, float motivation, int32_t x, int32_t y, bool fast, int32_t) { return patrol_to(u, motivation, x, y, fast); }
bool flirt_once_with(Chick* u, Unit*) { return flirt_once(u); }
// Bikers in a vehicle do nothing else than driving.
template <auto Fn> struct on_foot;
template <class T, class... A, int32_t (*Fn)(T*, float, A...)> struct on_foot<Fn> {
    static int32_t call(Biker* u, float motivation, A... a) { return u->unit().situation == Situation::InVehicle ? kNoMove : Fn(u, motivation, a...); }
};
int32_t walk_in_as_biker(Biker* u, float motivation, int32_t number, bool fast) { return u->walk_in(motivation, number, fast); }
int32_t attack_as_biker(Biker* u, float motivation, int32_t number, bool fast) {
    return u->unit().situation == Situation::InVehicle ? walk_to_thing(u, motivation, number, fast) : attack_as_supporter(u, motivation, number, fast);
}
constexpr int32_t kAttack = 11, kPunch = 12, kKick = 13;
int32_t attack_softly(Unit* u, float motivation, int32_t number, bool fast) { // also suits
    const int32_t move = attack_as_supporter(u, motivation, number, fast);
    return move == kPunch || move == kKick ? kAttack : move;
}
int32_t attack_bare_handed(Unit* u, float motivation, int32_t number, bool fast) { // hooligans and leaders keep their weapon for other plans
    const int32_t move = attack_as_supporter(u, motivation, number, fast);
    return move == kAttack ? kPunch : move;
}
template <class... A> int32_t never(Unit*, A...) { return kNoMove; }
template <class... A> int32_t stays(Unit*, A...) { return 0; }
Weapon* bare_hands(const Unit*) { return things_world()->weapons->hit[int32_t(UnitKind::Hooligan)][0].get(); }
Weapon* gun(const Unit*) { return things_world()->weapons->gun.get(); }
Weapon* tear_gas_weapon(const Unit*) { return things_world()->weapons->tear_gas.get(); }
int32_t drive_on_way(InnocentDriver* u, float motivation, int32_t x, int32_t y, uint32_t fast, int32_t near_enough) { return port::virtual_call<int32_t>(u, 149, motivation, x, y, fast, near_enough); }
int32_t always_ahead(InnocentDriver*, float, int32_t, int32_t, uint32_t, int32_t) { return 15; }
int32_t chant_as_leader(Leader* u, float, int32_t, int32_t, uint32_t) {
    constexpr int32_t kChanting = 16;
    if (Plan& p = u->plan.current(); Action(p.action) == Action::Chant) count_down(static_cast<CountedPlan*>(&p));
    return kChanting;
}
void idle_as_leader(Leader* u) { u->remember(make_plan(plans::kHold, 0, 0, 0.25f, false)); }
int32_t dance(Raver*, float) { return 24; }
int32_t employer(const Suit* u) { return u->employer; }
void make_suit_info(Suit* u, int32_t move) {
    make_hard_core_info(u, move);
    u->unit().ammo = 1;
}
void look_for(Brain* b) { look_around(unit_of(b)); }
void get_bored_in_squad(Brain* b) {
    Unit* const u = unit_of(b);
    port::virtual_call<void>(u, 129);
    u->remember(u->plan.current().copy());
}
void get_bored_as_police(Brain* b) {
    Unit* const u = unit_of(b);
    port::virtual_call<void>(u, 129);
    if (has_plan(u)) u->remember(u->plan.current().copy());
}
int32_t go_to_place_of(Police* u, float motivation, int32_t number, bool fast) { return u->walk_to_thing(motivation, number, fast); }
void anger_police_near(Police* u, float fear, int32_t, int32_t) { anger_police(u, fear); }
void nothing_near(RiotOfficer*, float, int32_t, int32_t) {} // the original looks who stands there and does nothing
int32_t walk_and_stand(RiotOfficer* u, float motivation, int32_t x, int32_t y, bool fast) { return u->walk_towards(motivation, x, y, fast, 0); }
void make_riot_info(RiotOfficer* u, int32_t move) {
    make_police_info(u, move);
    u->unit().weapon = 1;
}

// ---- parts of an object that have a virtual table of their own ------------------------------------------
template <class T> T* unit_of_driver(DriverPart* d) { return reinterpret_cast<T*>(reinterpret_cast<uint8_t*>(d) - offsetof(T, driver_part)); }
template <class T> DriverPart* driver_of(T* u) { return u ? &u->driver_part : nullptr; }
template <class T> uint8_t begin_drive_of(Brain* b, int32_t move) { return begin_drive(b, &static_cast<T*>(unit_of(b))->driver_part, move); }
template <class T> int32_t owner_of_driver(DriverPart* d) { return unit_of_driver<T>(d)->info->owner; }
template <class T> int32_t number_of_driver(DriverPart* d) { return unit_of_driver<T>(d)->info->number; }
template <class T, int32_t ThingInfo::*Member> void set_of_driver(DriverPart* d, int32_t v) { (*unit_of_driver<T>(d)->info).*Member = v; }
template <class T> void direct_driver(DriverPart* d, uint8_t v) { unit_of_driver<T>(d)->info->direction = v; }
int32_t owner_of(const Thing* t) { return t->info->owner; }
template <int32_t ThingInfo::*Member> void set_part(Thing* t, int32_t v) { (*t->info).*Member = v; }
void direct(Thing* t, uint8_t v) { t->info->direction = v; }
// From a part of T to another one.
template <class T, size_t kFrom, size_t kTo> void* whole(uint8_t* part) { return part - kFrom + kTo; }
template <bool (*Step)(ContainerThing*)> bool step_pushable(uint8_t* pushable) { return Step(static_cast<ContainerThing*>(whole<Car, offsetof(Car, pushable), offsetof(Car, thing)>(pushable))); }
bool step_part(uint8_t* pushable) { return port::virtual_call<bool>(static_cast<Thing*>(whole<PushableThing, offsetof(PushableThing, pushable), 0>(pushable)), 57); }
Move* move_of_car(void*, int32_t n) {
    constexpr int32_t kFirstOfCars = 15;
    return static_cast<Move*>((*move_table(n < kFirstOfCars ? MoveTable::Things : MoveTable::Cars))[n]);
}
template <class... A> void nothing_with(void*, A...) {}
int32_t nothing(void*) { return 0; }
template <bool kAnswer, class... A> bool says(void*, A...) { return kAnswer; }
void add_reserved(Brain* b, float v, uint32_t) { b->reserved_3d = float(double(b->reserved_3d) + v); }
void delete_through_table(Brain* b, float v, uint32_t unused) { port::virtual_call<void>(b, 3, v, unused); }

// ---- the map --------------------------------------------------------------------------------------------
void enter_sector(Sector* s, int32_t number) { s->add_thing(number); }
void leave_sector(Sector* s, int32_t number) { s->remove_thing(number); }
void copy_things(const Sector* s, Numbers* out) {
    out->set_count(s->things.count);
    std::copy(s->things.begin(), s->things.end(), out->begin());
}
template <int32_t SectorBorder::*Member> void set_vertex(SectorBorder* b, int32_t v) { b->*Member = v; }
void release_sector_borders(Sector* s) { s->borders->clear(); }
void release_sectors(Sectors* s) {
    base::destroy_object(s->sectors.get());
    base::destroy_object(s->borders.get());
    base::destroy_object(s->vertices.get());
}
void release_cells(KnowledgeMap* m) {
    if (m->cells) guest::free(m->cells.value);
    base::destroy_object(m->sectors.get());
}
void insert_places(Numbers* n, int32_t place, int32_t count) { static_cast<base::Array*>(n)->insert(place, count, 4); }
Numbers* insert_value(Numbers* n, int32_t place, const int32_t* value) {
    n->insert(place, *value);
    return n;
}
Numbers* append_value(Numbers* n, const int32_t* value) {
    n->append(*value);
    return n;
}

// ---- destructors ----------------------------------------------------------------------------------------
// release() has already given most things back; this is what is left.
void end_object(GameObject* o) { base::destruct_object(base::kLogic, o); }
void end_numbers(Numbers* n) { n->clear(); }
void end_move(Move* m) {
    m->name.clear();
    end_object(m);
}
void end_plan(Plan* p) {
    p->table = table(Table::Plan);
    delete_parts(p);
    end_object(p);
}
void end_unit(Unit* u) {
    end_plan(&u->plan);
    end(&u->brain);
    end_object(u);
}
void end_police(Police* u) {
    u->reserved_fd.clear();
    end_unit(u);
}
void end_shop_owner(ShopOwner* u) {
    u->attackers.clear();
    end_unit(u);
}
void end_container_thing(ContainerThing* t) {
    t->waits.clear();
    end_object(t);
}
void end_building(Building* b) {
    b->wall_y.clear();
    b->wall_x.clear();
    end_container_thing(b);
}
void end_train(ContainerThing* t) {
    static_cast<Train*>(car_of(t))->passengers.clear();
    end_container_thing(t);
}
void end_container_info(ContainerInfo* c) {
    c->contents.clear();
    end_object(c);
}
template <auto List> struct end_with_list;
template <class T, Numbers T::*List> struct end_with_list<List> {
    static void call(T* o) {
        (o->*List).clear();
        end_object(o);
    }
};
void end_ground(GroundMap* g) {
    for (int32_t i = int32_t(std::size(g->cells)); i-- > 0;) g->cells[i].clear();
    end_object(g);
}
void end_map(Map* m) {
    m->table = table(Table::Map);
    m->strategy = {};
    end_object(m);
}
void end_logic(Logic* l) {
    constexpr int32_t kNameBytes = 12;
    l->checkmarks.clear();
    l->names.reserve(0, kNameBytes);
    end_object(l);
}
addr delete_unit_of_brain(Brain* b, uint32_t give_back) { return port::virtual_call<addr>(unit_of(b), 2, give_back); }
// Things inside of cars and of their drivers: the memory begins in front of them.
template <auto End> uint8_t* delete_in_car(uint8_t* thing, uint32_t give_back) {
    []<class T>(void (*end)(T*), uint8_t* t) { end(reinterpret_cast<T*>(t)); }(End, thing);
    uint8_t* const block = thing - offsetof(Car, thing);
    if (give_back & 1) guest::free(guest::to_guest(block));
    return block;
}
WayPoint* delete_point(WayPoint* p, uint32_t give_back) {
    destruct(kLogicWays, p);
    if (give_back & 1) guest::free(guest::to_guest(p));
    return p;
}

GameObject* delete_move(Move* m, uint32_t give_back) {
    end_move(m);
    if (give_back & 1) guest::free(guest::to_guest(m));
    return m;
}
GameObject* delete_base_object(GameObject* o, uint32_t give_back) {
    static const addr base_table = port::place("logix", 0x10092334);
    o->table = base_table;
    if (give_back & 1) guest::free(guest::to_guest(o));
    return o;
}

// ---- arrays, matches and the rest -----------------------------------------------------------------------
int32_t compare_numbers_of(const int32_t* a, const int32_t* b) { return int32_t(uint32_t(*a) - uint32_t(*b)); }
base::Array* construct_array(base::Array* a, addr compare, int32_t count, int32_t step, int32_t size) {
    initialize(static_cast<Numbers&>(*a));
    a->compare = compare;
    a->step = step > 1 ? step : 16;
    a->reserve(count, size);
    return a;
}
base::Array* construct_numbers(base::Array* a, int32_t count, int32_t step) { return construct_array(a, compare_numbers(), count, step, 4); }
base::Array* construct_no_numbers(base::Array* a) { return construct_numbers(a, 0, 0); }
base::Array* construct_names(base::Array* a, int32_t count, int32_t step) { return construct_array(a, port::place("logix", 0x1004b860), count, step, 12); }
int32_t distance_along(int32_t ax, int32_t ay, int32_t bx, int32_t by) { return distance(ax, ay, bx, by); }
void list_things_within(const ThingSector* s, int32_t x, int32_t y, int32_t range, int32_t kind, Numbers* found) { things_within(s, x, y, range, kind, found); }
void list_things_around(const ThingSector* s, Thing* t, int32_t range, int32_t kind, Numbers* found) { things_around(s, t, range, kind, found); }
void begin_match(int32_t type, int32_t players, const Numbers* values, const Numbers* places) {
    constexpr uint32_t kSeed = 666;               // the same in all programs of the match
    set_up_match(world(), type, players, values, places);
    random().seed(kSeed);
}
template <addr kVariable> int32_t variable() { return guest::ref<int32_t>(port::place("logix", kVariable)); }
// Every source file has a variable for this, and none is ever used.
template <addr kVariable> void set_radians() { guest::ref<double>(port::place("logix", kVariable)) = std::numbers::pi * (1.0 / 180.0); }
// A way from sector to sector that nothing in the game uses.
bool load_route(SectorPath* p, base::XIIIStream* s) {
    s->read_integer(&p->reserved_c);
    p->reserved_8 = base::allocate(p->reserved_c * 4);
    for (int32_t i = 0; i < int32_t(p->reserved_c); ++i) s->read_integer(guest::ptr<int32_t>(p->reserved_8) + i);
    return true;
}
bool save_route(const SectorPath* p, base::XIIIStream* s) {
    s->write_integer(p->reserved_c);
    for (int32_t i = 0; i < int32_t(p->reserved_c); ++i) s->write_integer(guest::ptr<uint32_t>(p->reserved_8)[i]);
    return true;
}

constexpr port::Binding kUnits[] = {
    at<&answer_as_supporter>(0x10017e40, "Supporter::answer_notices"), at<&get_bored_as_supporter>(0x100183f0, "Supporter::get_bored"), at<&find_door_as_supporter>(0x10017b30, "Supporter::find_other_door"), at<&expand_supporter_plan>(0x10019830, "Supporter::expand_plan"),
    at<&feel_as_supporter>(0x100181d0, "Supporter::feel"), at<&sober_up_as_supporter>(0x10018160, "Supporter::sober_up"), at<&scare_supporter>(0x10018e80, "Supporter::scare"), at<&scare_supporter_from>(0x10018ee0, "Supporter::scare_silently"),
    at<&make_supporter_info>(0x10018140, "Supporter::make_info"), at<&look_for_fight>(0x10018780, "Supporter::look_for_fight"), at<&get_drunk>(0x10018c50, "Supporter::get_drunk"), at<&follow_leader>(0x100185e0, "Supporter::follow_leader"),
    at<&follow_chick>(0x10018450, "Supporter::follow_chick"), at<&idle_as_supporter>(0x10019420, "Supporter::idle"), at<&nearest_enemy>(0x10019b40, "Supporter::nearest_enemy"), at<&nearest_bricks>(0x10019dd0, "Supporter::nearest_bricks"),
    at<&attack_as_supporter>(0x10018fb0, "Supporter::attack"), at<&pick_up_brick_from>(0x10019080, "Supporter::pick_up_brick"), at<&chant_as_supporter>(0x100192c0, "Supporter::chant"), at<&shop_as_supporter>(0x10019ef0, "Supporter::loot"),
    at<&go_berserk>(0x10019f70, "Supporter::ambient"), at<&take_brick>(0x100190c0, "Supporter::take_brick"), at<&is_alive>(0x10017db0, "Thing::is_alive"), at<&fence_sides>(0x10027d80, "Fence::sides"),
    at<&get_bored_as_hard_core>(0x100139a0, "HardCore::get_bored"), at<&find_door_as_hard_core>(0x100139e0, "HardCore::find_other_door"), at<&expand_hard_core_plan>(0x10013e00, "HardCore::expand_plan"), at<&set_leader>(0x100137a0, "HardCore::set_leader"),
    at<&make_hard_core_info>(0x100137e0, "HardCore::make_info"), at<&has_plan>(0x100138a0, "HardCore::has_plan"), at<&die_as_hard_core>(0x100138c0, "HardCore::die"), at<&sober_up_as_hard_core>(0x10013970, "HardCore::sober_up"),
    at<&idle_as_hard_core>(0x10013cc0, "HardCore::idle"), at<&take_dope>(0x10014240, "HardCore::take_dope"), at<&enjoy_company>(0x100142b0, "HardCore::enjoy_company"), at<&drink_as_hard_core>(0x100144f0, "HardCore::drink"),
    at<&loot_building>(0x10013a80, "HardCore::loot"), at<&attack_as_supporter>(0x10013b30, "HardCore::attack"), at<&fetch_dope>(0x10013b50, "HardCore::fetch_dope"), at<&patrol_step>(0x10013bf0, "HardCore::patrol"),
    at<&throw_at_anybody>(0x10014340, "HardCore::throw_at_anybody"), at<static_cast<int32_t (*)(Biker*, float, int32_t, int32_t, bool, int32_t)>(&walk_or_drive)>(0x10011460, "Biker::walk_towards"), at<static_cast<int32_t (*)(RiotOfficer*, float, int32_t, int32_t, bool, int32_t)>(&walk_or_drive)>(0x10008ce0, "RiotOfficer::walk_towards"), at<static_cast<int32_t (*)(Biker*, float, int32_t, int32_t, bool, int32_t)>(&drive_towards)>(0x10011c40, "Biker::drive_towards"),
    at<static_cast<int32_t (*)(RiotOfficer*, float, int32_t, int32_t, bool, int32_t)>(&drive_towards)>(0x100085e0, "RiotOfficer::drive_towards"), at<&begin_drive_of<Biker>>(0x100113f0, "Biker::begin_move"), at<&begin_drive_of<RiotOfficer>>(0x10008f70, "RiotOfficer::begin_move"), at<&expand_biker_plan>(0x10012160, "Biker::expand_plan"),
    at<&give_up_biker_plan>(0x100125a0, "Biker::give_up_plan"), at<static_cast<void (*)(Biker*, float*, int32_t, int32_t)>(&rate_drives_of)>(0x10011500, "Biker::rate_drives"), at<static_cast<void (*)(RiotOfficer*, float*, int32_t, int32_t)>(&rate_drives_of)>(0x10008d80, "RiotOfficer::rate_drives"), at<static_cast<int32_t (*)(Biker*, int32_t)>(&look_ahead_of)>(0x10011700, "Biker::look_ahead"),
    at<static_cast<int32_t (*)(RiotOfficer*, int32_t)>(&look_ahead_of)>(0x10008a80, "RiotOfficer::look_ahead"), at<static_cast<int32_t (*)(Biker*, int32_t)>(&sound_horn_of)>(0x10011a80, "Biker::sound_horn"), at<static_cast<int32_t (*)(RiotOfficer*, int32_t)>(&sound_horn_of)>(0x10008930, "RiotOfficer::sound_horn"), at<&runs_over>(0x10011920, "Biker::runs_over"),
    at<&walk_in_as_biker>(0x10011c20, "Biker::hijack"), at<&on_foot<&flee_from>::call>(0x10011f60, "Biker::flee_from"), at<&on_foot<&walk_in>::call>(0x10011f90, "Biker::walk_in"), at<&on_foot<&shop_as_supporter>::call>(0x10011fc0, "Biker::loot"),
    at<&attack_as_biker>(0x10011ff0, "Biker::attack"), at<&on_foot<&chant_as_supporter>::call>(0x10012030, "Biker::chant"), at<&on_foot<&throw_brick_at>::call>(0x10012050, "Biker::throw_brick_at"), at<&on_foot<&loot_building>::call>(0x10012080, "Biker::loot_inside"),
    at<&on_foot<&patrol_step>::call>(0x100120b0, "Biker::patrol"), at<&on_foot<&pick_up_brick_from>::call>(0x100120f0, "Biker::pick_up_brick"), at<&on_foot<&step_aside>::call>(0x10012120, "Biker::step_aside"), at<&strength>(0x10012150, "Biker::strength"),
    at<&move_baricade>(0x10012810, "Bulch::move_baricade"), at<&expand_bulch_plan>(0x10012ae0, "Bulch::expand_plan"), at<&flirt_with>(0x100132d0, "Chick::flirt_with"), at<&flirt_once_with>(0x100133e0, "Chick::flirt_once"),
    at<&charm>(0x10013580, "Chick::charm"), at<&expand_chick_plan>(0x10013410, "Chick::expand_plan"), at<&find_door_as_chick>(0x10013600, "Chick::find_other_door"), at<&attack_softly>(0x100175c0, "Chick::attack"),
    at<&never<uint32_t, uint32_t, uint32_t, uint32_t>>(0x10013370, "Unit::no_move(4)"), at<&never<uint32_t, uint32_t, uint32_t>>(0x10013380, "Unit::no_move(3)"), at<&throw_molotov_at>(0x100146c0, "Hooligan::throw_molotov_at"), at<&throw_molotov_to>(0x10014760, "Hooligan::throw_molotov_to"),
    at<&hooligan_weapon>(0x10014850, "Hooligan::weapon"), at<&bare_hands>(0x10014880, "Hooligan::weapon_in_hand"), at<&begin_move_as_hooligan>(0x10014970, "Hooligan::begin_move"), at<&expand_hooligan_plan>(0x10014bc0, "Hooligan::expand_plan"),
    at<&attack_bare_handed>(0x100157e0, "Hooligan::attack"), at<&begin_move>(0x10014ff0, "InnocentDriver::begin_move"), at<&drive_on_way>(0x10015000, "InnocentDriver::walk_towards"), at<&always_ahead>(0x10015030, "InnocentDriver::drive_towards"),
    at<&set_part<&ThingInfo::x>>(0x10015060, "Thing::set_x"), at<&set_part<&ThingInfo::y>>(0x10015070, "Thing::set_y"), at<&set_part<&ThingInfo::z>>(0x10015080, "Thing::set_z"), at<&direct>(0x10015090, "Thing::set_direction"),
    at<static_cast<void (*)(Leader*, int32_t)>(&make_leader_info)>(0x10015450, "Leader::make_info"), at<&react>(0x10015590, "Leader::react"), at<&expand_leader_plan>(0x100155a0, "Leader::expand_plan"), at<&chant_as_leader>(0x100156a0, "Leader::chant"),
    at<&idle_as_leader>(0x100156e0, "Leader::idle"), at<&shoot_as_leader>(0x10015810, "Leader::shoot"), at<&after_loading_leader>(0x100159a0, "Leader::after_loading"), at<&burgle_building>(0x10015bc0, "Rat::burgle"),
    at<&answer_as_raver>(0x10015f10, "Raver::answer_notices"), at<&join_rave_at>(0x100160a0, "Raver::join_rave"), at<&dance>(0x10016130, "Raver::rave"), at<&set_wait_as_raver>(0x10016140, "Raver::set_wait"),
    at<&step_raver>(0x10016180, "Raver::step"), at<&expand_raver_plan>(0x100161b0, "Raver::expand_plan"), at<&answer_as_shop_owner>(0x10016740, "ShopOwner::answer_notices"), at<&give_up_shop_owner_plan>(0x10016ab0, "ShopOwner::give_up_plan"),
    at<&shoot_as_shop_owner>(0x10016b00, "ShopOwner::shoot"), at<&find_shop>(0x10016ca0, "ShopOwner::find_shop"), at<&gun>(0x10016df0, "ShopOwner::weapon_in_hand"), at<&daze_shop_owner>(0x10016e10, "ShopOwner::daze"),
    at<&lay_bomb_at>(0x100172f0, "Suit::lay_bomb"), at<&open_safe>(0x100173d0, "Suit::open_safe"), at<&begin_bomb>(0x10017490, "Suit::begin_bomb"), at<&begin_safe>(0x100174c0, "Suit::begin_safe"),
    at<&give_up_suit_plan>(0x10017520, "Suit::give_up_plan"), at<&set_suit_plan>(0x10017570, "Suit::set_plan"), at<&flee_as_suit>(0x100175f0, "Suit::flee_from"), at<&make_suit_info>(0x10017630, "Suit::make_info"),
    at<&expand_suit_plan>(0x100176a0, "Suit::expand_plan"), at<&employer>(0x10017790, "Suit::employer"), at<&answer_as_police>(0x10009c60, "Police::answer_notices"), at<&find_door_as_police>(0x10009fe0, "Police::find_other_door"),
    at<&judge_crowd>(0x1000a5b0, "Police::judge_crowd"), at<&look_for>(0x10009c50, "Police::look"), at<&get_bored_as_police>(0x10009fa0, "Police::get_bored"), at<&get_bored_in_squad>(0x10007dc0, "RiotOfficer::get_bored"),
    at<static_cast<bool (*)(Unit*, float)>(&hurt)>(0x10009570, "Police::hurt"), at<&go_to_place_of>(0x10009580, "Police::investigate"), at<&arrest_unit>(0x100095a0, "Police::arrest"), at<&lead_prisoner>(0x10009a00, "Police::lead_prisoner"),
    at<&attack_as_police>(0x10009aa0, "Police::attack"), at<&shoot_as_police>(0x1000aba0, "Police::shoot"), at<&stays<uint32_t, uint32_t, uint32_t>>(0x10009c10, "Police::flee_from"), at<&walk_towards>(0x10009c20, "Police::patrol"),
    at<static_cast<void (*)(Unit*)>(&die)>(0x1000a100, "Police::die"), at<&set_police_plan>(0x1000a110, "Police::set_plan"), at<&make_police_info>(0x1000a440, "Police::make_info"), at<&give_up_plan>(0x1000a540, "Police::give_up_plan"),
    at<&scare_police>(0x1000a900, "Police::scare"), at<&scare_police>(0x100080b0, "RiotOfficer::scare"), at<&anger_police_near>(0x1000a960, "Police::scare_silently"), at<&idle_as_police>(0x1000aa70, "Police::idle"),
    at<&nothing_near>(0x100080d0, "RiotOfficer::scare_silently"), at<&hold_line>(0x10008100, "RiotOfficer::hold_line"), at<&walk_and_stand>(0x100083d0, "RiotOfficer::stand_by"), at<&walk_to_thing>(0x10008400, "RiotOfficer::assist"),
    at<&throw_gas>(0x10008420, "RiotOfficer::throw_gas"), at<&make_riot_info>(0x10008530, "RiotOfficer::make_info"), at<&tear_gas_weapon>(0x100085a0, "RiotOfficer::weapon_in_hand"), at<&driver_of<RiotOfficer>>(0x100085c0, "RiotOfficer::driver"),
    at<&driver_of<Biker>>(0x100113d0, "Biker::driver"), at<&driver_of<InnocentDriver>>(0x10014fe0, "InnocentDriver::driver"),
    at<&owner_of_driver<RiotOfficer>>(0x10008ff0, "RiotOfficer::driver.owner"), at<&set_of_driver<RiotOfficer, &ThingInfo::x>>(0x10009000, "RiotOfficer::driver.set_x"), at<&set_of_driver<RiotOfficer, &ThingInfo::y>>(0x10009010, "RiotOfficer::driver.set_y"),
    at<&set_of_driver<RiotOfficer, &ThingInfo::z>>(0x10009020, "RiotOfficer::driver.set_z"), at<&direct_driver<RiotOfficer>>(0x10009030, "RiotOfficer::driver.set_direction"), at<&number_of_driver<RiotOfficer>>(0x100085d0, "RiotOfficer::driver.number"),
    at<&owner_of_driver<Biker>>(0x10012640, "Biker::driver.owner"), at<&set_of_driver<Biker, &ThingInfo::x>>(0x10012650, "Biker::driver.set_x"), at<&set_of_driver<Biker, &ThingInfo::y>>(0x10012660, "Biker::driver.set_y"),
    at<&set_of_driver<Biker, &ThingInfo::z>>(0x10012670, "Biker::driver.set_z"), at<&direct_driver<Biker>>(0x10012680, "Biker::driver.set_direction"), at<&number_of_driver<Biker>>(0x100113e0, "Biker::driver.number"),
    at<&owner_of_driver<InnocentDriver>>(0x100150c0, "InnocentDriver::driver.owner"), at<&set_of_driver<InnocentDriver, &ThingInfo::x>>(0x100150d0, "InnocentDriver::driver.set_x"), at<&set_of_driver<InnocentDriver, &ThingInfo::y>>(0x100150e0, "InnocentDriver::driver.set_y"),
    at<&set_of_driver<InnocentDriver, &ThingInfo::z>>(0x100150f0, "InnocentDriver::driver.set_z"), at<&direct_driver<InnocentDriver>>(0x10015100, "InnocentDriver::driver.set_direction"), at<&number_of_driver<InnocentDriver>>(0x100150a0, "InnocentDriver::driver.number"),
};
constexpr port::Binding kMatches[] = {
    at<&set_up_match>(0x100546d0, "Logic::set_up_match"), at<&spawn_team>(0x10054d70, "Logic::spawn_team"), at<&surrender>(0x10055900, "Logic::surrender"), at<static_cast<void (*)(Logic*, int32_t)>(&stop_traffic)>(0x10055ce0, "Logic::stop_traffic"),
    at<&announce_result>(0x1004ef70, "Logic::announce_result"), at<&Method<&triggers::GameOverEvent::execute>::call>(0x1004bff0, "GameOverEvent::execute"), at<&list_things_within>(0x100295c0, "ThingSector::things_within"), at<static_cast<Unit* (*)(const ThingSector*, int32_t, int32_t)>(&nearest_unit)>(0x100296a0, "ThingSector::nearest_unit"),
    at<&list_things_around>(0x100297a0, "ThingSector::things_around"), at<&delete_move>(0x10001390, "CarReverseRight::delete"), at<&delete_move>(0x10001950, "MoveDiagonal::delete"), at<&end_plan>(0x10009970, "PlanArrest::~Plan"),
    at<&end_object>(0x1002bf30, "Player::~Player"), at<&delete_base_object>(0x1005e210, "Object::delete"), at<&construct_numbers>(0x1001a560, "Numbers::Numbers"), at<&construct_no_numbers>(0x1005d650, "Numbers::Numbers(0)"),
    at<&construct_names>(0x1004d530, "Names::Names"), at<&load_route>(0x100656c0, "SectorPath::load"), at<&save_route>(0x10065750, "SectorPath::save"),
    at<&compare_numbers_of, Cdecl>(0x100045b0, "compare_numbers"), at<&begin_match, Cdecl>(0x1005a400, "LogicSetupMultiPlayerGame"), at<&set_param_by_cheat, Cdecl>(0x1005dc70, "CheetPlayerParam"), at<&variable<0x100c418c>, Cdecl>(0x1005d9a0, "GetFrameSpeed"),
    at<&variable<0x100b9e6c>, Cdecl>(0x1005dd10, "GetTechLevel"), at<&distance_along, Cdecl>(0x10067190, "way_distance"), at<&set_radians<0x100c4310>, Cdecl>(0x100643b0, "set_radians"), at<&set_radians<0x100c4548>, Cdecl>(0x10066680, "set_radians"),
    at<&set_radians<0x100c4550>, Cdecl>(0x100671c0, "set_radians"), at<&set_radians<0x100c4558>, Cdecl>(0x100690f0, "set_radians"),
};
constexpr port::Binding kDescriptions[] = {
    at<&describe_unit>(0x10010480, "Unit::describe"), at<&describe_unit>(0x100080f0, "RiotOfficer::describe"), at<&describe_police>(0x1000a550, "Police::describe"), at<&describe_chick>(0x100135b0, "Chick::describe"),
    at<&describe_hooligan>(0x100148a0, "Hooligan::describe"), at<&describe_record>(0x1005be80, "ThingInfo::describe"), at<&describe_unit_record>(0x1005bf40, "UnitInfo::describe"), at<&describe_leader_record>(0x1005bfb0, "LeaderInfo::describe"),
    at<&describe_container_record>(0x1005c050, "ContainerInfo::describe"), at<&describe_building_record>(0x1005c110, "BuildingInfo::describe"), at<&describe_pub_record>(0x1005c1e0, "PubInfo::describe"), at<&describe_store_record>(0x1005d160, "ShackInfo::describe"),
};
constexpr port::Binding kParts[] = { // fault of the original: the plan that a policeman is carrying out is never given back
    at<static_cast<void (*)(Thing*)>(&release)>(0x10009560, "Police::release"), at<static_cast<void (*)(Thing*)>(&release)>(0x10007db0, "RiotOfficer::release"), at<static_cast<void (*)(Unit*)>(&release)>(0x10013790, "HardCore::release"), at<static_cast<void (*)(Unit*)>(&release)>(0x10017b20, "Supporter::release"),
    at<static_cast<void (*)(ContainerThing*)>(&release)>(0x1001eb80, "Building::release"), at<static_cast<void (*)(ContainerThing*)>(&release)>(0x100069b0, "Pub::release"), at<static_cast<bool (*)(Building*)>(&step)>(0x100056a0, "DopeHouse::step"), at<static_cast<void (*)(ContainerThing*)>(&after_loading)>(0x10005da0, "PoliceStation::after_loading"),
    at<static_cast<void (*)(ContainerThing*, Unit*)>(&let_out)>(0x100064b0, "Pub::let_out"), at<&after_loading_car>(0x1001fcb0, "PoliceBus::after_loading"), at<&owner_of>(0x1001eb90, "Thing::owner"), at<&nothing_with<>>(0x100042f0, "does_nothing(0)"),
    at<&nothing_with<>>(0x10063b20, "Brain::does_nothing"), at<&nothing_with<uint32_t>>(0x10063420, "Brain::does_nothing(1)"), at<&nothing_with<uint32_t>>(0x10004130, "Thing::set_plan"), at<&nothing_with<uint32_t>>(0x10004140, "Thing::add_plan"),
    at<&says<true, uint32_t>>(0x10004740, "answers_yes(1)"), at<&says<false, uint32_t>>(0x1005f9b0, "answers_no(1)"), at<&says<false, uint32_t, uint32_t>>(0x10061180, "answers_no(2)"), at<&nothing>(0x10078f30, "Driver::nothing"), at<&add_reserved>(0x100640a0, "Brain::add_reserved"),
    at<&delete_through_table>(0x10063b30, "Brain::add_reserved(call)"), at<&move_of_car>(0x1001dcf0, "Car::move_at"), at<&whole<Car, offsetof(Car, pushable), offsetof(Car, thing)>>(0x1001ce10, "Car::pushable.thing"), at<&whole<PoliceBus, offsetof(PoliceBus, jail), offsetof(Car, thing)>>(0x1001cf30, "PoliceBus::jail.thing"),
    at<&whole<PoliceStation, offsetof(PoliceStation, jail), 0>>(0x10005d90, "PoliceStation::jail.thing"), at<&whole<PushableThing, offsetof(PushableThing, pushable), 0>>(0x10025d70, "PushableThing::pushable.thing"), at<&whole<TrainConductor, offsetof(TrainConductor, unit), 0>>(0x1001fb20, "TrainConductor::driver"), at<&step_pushable<static_cast<bool (*)(ContainerThing*)>(&step)>>(0x1001fd40, "Car::pushable.step"),
    at<&step_pushable<&step_train>>(0x1001fd30, "Train::pushable.step"), at<&step_part>(0x10027df0, "PushableThing::pushable.step"), at<&set_part<&ThingInfo::x>>(0x1001cd10, "BusDriver::thing.set_x"), at<&set_part<&ThingInfo::y>>(0x1001cd20, "BusDriver::thing.set_y"),
    at<&set_part<&ThingInfo::z>>(0x1001cd30, "BusDriver::thing.set_z"), at<&direct>(0x1001cd40, "BusDriver::thing.set_direction"), at<&set_part<&ThingInfo::x>>(0x1001fd50, "TrainConductor::unit.set_x"), at<&set_part<&ThingInfo::y>>(0x1001fd60, "TrainConductor::unit.set_y"),
    at<&set_part<&ThingInfo::z>>(0x1001fd70, "TrainConductor::unit.set_z"), at<&direct>(0x1001fd80, "TrainConductor::unit.set_direction"), at<&enter_sector>(0x100657d0, "Sector::add_thing"), at<&leave_sector>(0x10065850, "Sector::remove_thing"),
    at<&copy_things>(0x100658a0, "Sector::copy_things"), at<&set_vertex<&SectorBorder::a>>(0x10064480, "SectorBorder::set_a"), at<&set_vertex<&SectorBorder::b>>(0x10064520, "SectorBorder::set_b"), at<&release_sector_borders>(0x10064d40, "Sector::release"),
    at<&release_sectors>(0x100652f0, "Sectors::release"), at<&release_cells>(0x10065d80, "KnowledgeMap::release"), at<&end_numbers>(0x10004300, "Numbers::~Numbers"), at<&end_numbers>(0x10067f80, "PointList::~PointList"),
    at<&end_container_thing>(0x10004350, "Bank::~ContainerThing"), at<&end_container_thing>(0x100057c0, "Warehouse::~Warehouse"), at<&end_container_thing>(0x1001cf70, "Car::~Car"), at<&end_container_thing>(0x1001cfe0, "PoliceBus::~PoliceBus"),
    at<&end_with_list<&Lane::cars>::call>(0x1001a800, "Lane::~Lane"), at<&end_with_list<&Traffic::waiting>::call>(0x1001ac00, "Traffic::~Traffic"), at<&end_with_list<&Sector::things>::call>(0x10064d70, "Sector::~Sector"), at<&end_ground>(0x1005d660, "GroundMap::~GroundMap"),
    at<&end_train>(0x1001f460, "Train::~Train"), at<&end_unit>(0x1001faa0, "TrainConductor::~TrainConductor"), at<&end_object>(0x1001c970, "BusDriver::~BusDriver"), at<&end_object>(0x1004bc30, "Event::~Event"),
    at<&end_map>(0x10028230, "Map::~Map"), at<&end_logic>(0x1004d5d0, "Logic::~Logic"), at<&delete_in_car<&end_container_thing>>(0x1001dc60, "Car::delete"), at<&delete_in_car<&end_container_thing>>(0x1001cf40, "PoliceBus::delete"),
    at<&delete_in_car<&end_train>>(0x1001f430, "Train::delete"), at<&delete_in_car<&end_object>>(0x1001c940, "BusDriver::delete"), at<&delete_in_car<&end_unit>>(0x1001fa70, "TrainConductor::delete"), at<&end_police>(0x10007c30, "RiotOfficer::~RiotOfficer"),
    at<&end_police>(0x10007cc0, "Police::~Police"), at<&end_shop_owner>(0x100166b0, "ShopOwner::~ShopOwner"), at<&delete_point>(0x100687f0, "WayPoint::delete"), at<&insert_places>(0x1002d2c0, "Numbers::insert"),
    at<&insert_value>(0x1002d660, "Numbers::insert_value"), at<&append_value>(0x1005d5f0, "Numbers::append_value"),
    at<&delete_unit_of_brain>(0x10008fe0, "Unit::delete(brain)"), at<&delete_unit_of_brain>(0x1000acf0, "Unit::delete(brain)"), at<&delete_unit_of_brain>(0x10011200, "Unit::delete(brain)"), at<&delete_unit_of_brain>(0x10012630, "Unit::delete(brain)"), at<&delete_unit_of_brain>(0x10012f30, "Unit::delete(brain)"), at<&delete_unit_of_brain>(0x10013660, "Unit::delete(brain)"), at<&delete_unit_of_brain>(0x10014530, "Unit::delete(brain)"), at<&delete_unit_of_brain>(0x10014d00, "Unit::delete(brain)"), at<&delete_unit_of_brain>(0x100150b0, "Unit::delete(brain)"), at<&delete_unit_of_brain>(0x10015a70, "Unit::delete(brain)"), at<&delete_unit_of_brain>(0x10015d10, "Unit::delete(brain)"), at<&delete_unit_of_brain>(0x100161e0, "Unit::delete(brain)"), at<&delete_unit_of_brain>(0x10016e40, "Unit::delete(brain)"), at<&delete_unit_of_brain>(0x100177b0, "Unit::delete(brain)"), at<&delete_unit_of_brain>(0x1001a0f0, "Unit::delete(brain)"), at<&delete_unit_of_brain>(0x1001fd90, "Unit::delete(brain)"),
};
constexpr port::Binding kDestructors[] = {
    at<&end_move>(0x100010b0, "Move::~Move"), at<&end_move>(0x10001100, "Move::~Move"), at<&end_move>(0x10001290, "Move::~Move"), at<&end_move>(0x100013b0, "Move::~Move"), at<&end_move>(0x100014f0, "Move::~Move"), at<&end_move>(0x10001720, "Move::~Move"), at<&end_move>(0x10001970, "Move::~Move"), at<&end_move>(0x10001c30, "Move::~Move"), at<&end_move>(0x10001d80, "Move::~Move"), at<&end_move>(0x10001fb0, "Move::~Move"), at<&end_move>(0x100021c0, "Move::~Move"), at<&end_move>(0x10002360, "Move::~Move"), at<&end_move>(0x10002540, "Move::~Move"), at<&end_move>(0x10002730, "Move::~Move"), at<&end_move>(0x100029a0, "Move::~Move"), at<&end_move>(0x10002b90, "Move::~Move"), at<&end_move>(0x10002d50, "Move::~Move"), at<&end_move>(0x10002eb0, "Move::~Move"), at<&end_move>(0x10003060, "Move::~Move"), at<&end_move>(0x10003200, "Move::~Move"), at<&end_move>(0x100033b0, "Move::~Move"), at<&end_move>(0x10003510, "Move::~Move"), at<&end_move>(0x10003670, "Move::~Move"), at<&end_move>(0x10003830, "Move::~Move"), at<&end_move>(0x10003950, "Move::~Move"), at<&end_move>(0x10003cb0, "Move::~Move"), at<&end_move>(0x10003e60, "Move::~Move"), at<&end_move>(0x10003fd0, "Move::~Move"),
    at<&end_plan>(0x10020470, "Plan::~Plan"), at<&end_plan>(0x100210b0, "Plan::~Plan"), at<&end_plan>(0x10021310, "Plan::~Plan"), at<&end_plan>(0x10021620, "Plan::~Plan"), at<&end_plan>(0x10021be0, "Plan::~Plan"), at<&end_plan>(0x10021ef0, "Plan::~Plan"), at<&end_plan>(0x10022100, "Plan::~Plan"), at<&end_plan>(0x10022310, "Plan::~Plan"), at<&end_plan>(0x10022570, "Plan::~Plan"), at<&end_plan>(0x100227d0, "Plan::~Plan"), at<&end_plan>(0x10022a00, "Plan::~Plan"), at<&end_plan>(0x10022da0, "Plan::~Plan"), at<&end_plan>(0x10023110, "Plan::~Plan"), at<&end_plan>(0x10023360, "Plan::~Plan"), at<&end_plan>(0x100235c0, "Plan::~Plan"), at<&end_plan>(0x10023810, "Plan::~Plan"), at<&end_plan>(0x10023a70, "Plan::~Plan"), at<&end_plan>(0x10023cd0, "Plan::~Plan"), at<&end_plan>(0x10024360, "Plan::~Plan"), at<&end_plan>(0x100245c0, "Plan::~Plan"), at<&end_plan>(0x10024820, "Plan::~Plan"), at<&end_plan>(0x10024a80, "Plan::~Plan"), at<&end_plan>(0x10024ce0, "Plan::~Plan"), at<&end_plan>(0x10024f40, "Plan::~Plan"), at<&end_plan>(0x100251c0, "Plan::~Plan"), at<&end_plan>(0x10025610, "Plan::~Plan"),
    at<&end_building>(0x10004230, "Building::~Building"), at<&end_building>(0x100049a0, "Building::~Building"), at<&end_building>(0x10005460, "Building::~Building"), at<&end_building>(0x10005cd0, "Building::~Building"), at<&end_building>(0x100068f0, "Building::~Building"), at<&end_building>(0x10006a60, "Building::~Building"), at<&end_building>(0x10006c80, "Building::~Building"), at<&end_building>(0x100070e0, "Building::~Building"), at<&end_building>(0x10007690, "Building::~Building"),
    at<&end_unit>(0x10007d50, "Unit::~Unit"), at<&end_unit>(0x100112d0, "Unit::~Unit"), at<&end_unit>(0x10011330, "Unit::~Unit"), at<&end_unit>(0x100127b0, "Unit::~Unit"), at<&end_unit>(0x10013270, "Unit::~Unit"), at<&end_unit>(0x10014660, "Unit::~Unit"), at<&end_unit>(0x10014f80, "Unit::~Unit"), at<&end_unit>(0x10015210, "Unit::~Unit"), at<&end_unit>(0x10015b20, "Unit::~Unit"), at<&end_unit>(0x10015e60, "Unit::~Unit"), at<&end_unit>(0x10017290, "Unit::~Unit"), at<&end_unit>(0x10017ac0, "Unit::~Unit"),
    at<&end_container_info>(0x1001de80, "ContainerInfo::~ContainerInfo"), at<&end_container_info>(0x1005c3f0, "ContainerInfo::~ContainerInfo"), at<&end_container_info>(0x1005c790, "ContainerInfo::~ContainerInfo"), at<&end_container_info>(0x1005ca00, "ContainerInfo::~ContainerInfo"), at<&end_container_info>(0x1005d100, "ContainerInfo::~ContainerInfo"),
};
} // namespace
std::span<const port::Binding> character_bindings() {
    static const std::vector<port::Binding> all = [] {
        std::vector<port::Binding> v;
        for (const std::span<const port::Binding> table : {std::span<const port::Binding>(kUnits), std::span<const port::Binding>(kMatches), std::span<const port::Binding>(kDescriptions), std::span<const port::Binding>(kParts), std::span<const port::Binding>(kDestructors)})
            v.insert(v.end(), table.begin(), table.end());
        return v;
    }();
    return all;
}
} // namespace hgn::logic
