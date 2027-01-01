// Rules of the game: players, things, orders, map, time. Where the rewritten functions sit in the original files.
#include "base/text.h"
#include "logic/bind.h"
#include "logic/bindings.h"
#include "logic/combat.h"
#include "logic/info.h"
#include "logic/map.h"
#include "logic/orders.h"
#include "logic/plans.h"
#include "logic/player.h"
#include "logic/units.h"
#include "logic/ways.h"
#include "logic/weapons.h"
#include "logic/world.h"
#include <vector>

namespace hgn::logic {
std::span<const port::Binding> record_bindings();
std::span<const port::Binding> unit_bindings();
std::span<const port::Binding> way_bindings();
std::span<const port::Binding> object_bindings();
std::span<const port::Binding> character_bindings();
std::span<const port::Binding> saving_bindings();
namespace {

// ---- small functions that only read or write one member -------------------------------------------------
template <class T, class V, V T::*Member> V read(const T* o) { return o->*Member; }
double health_damage(const Weapon* w) { return w->health_damage; }
double consciousness_damage(const Weapon* w) { return w->consciousness_damage; }
double whole_damage(const Weapon* w) { return double(w->consciousness_damage) + double(w->health_damage); }
double splash_range(const Weapon* w) { return w->splash_range; }
bool reaches(const Weapon* w, int32_t distance) { return distance <= w->attack_range; }
addr weapon_name(const Weapon* w) { return w->name.value; }
int32_t execution_time(const Weapon* w) { return w->execution_time; } // the same code reads PriceList::beer and a player's param
int32_t price(const Weapon* w) { return w->price; }
void set_most(ContainerInfo* c, int32_t most) { c->most = most; }
int32_t content_count(const ContainerInfo* c) { return c->contents.count; }
const Numbers* contents(const ContainerInfo* c) { return &c->contents; }
bool is_full(const ContainerInfo* c) { return c->most <= c->contents.count; }
void set_exit(ContainerInfo* c, int32_t x, int32_t y) { c->exit_x = x; c->exit_y = y; }
void relative_exit(const ContainerInfo* c, int32_t* x, int32_t* y) { *x = c->exit_x; *y = c->exit_y; }
void add_content(ContainerInfo* c, int32_t number) { c->contents.append(number); }
bool is_suit_chick(const ThingInfo* t) { return t->status & status::kSuitChick; }
bool point(const GroundMap* g, int32_t direction, int32_t i, int32_t* x, int32_t* y) { return g->point(direction, i, *x, *y); }
const Numbers* params(const Player* p) { return p->params.get(); }
void rename_leader(Leader* l, const char* name) { l->leader().rename(name); }

// ---- constructors with the parameters of the original ---------------------------------------------------
ThingInfo* thing_info(ThingInfo* t, int32_t x, int32_t y, int32_t z, uint8_t direction, int32_t owner) { return construct(t, x, y, z, direction, owner); }
UnitInfo* unit_info(UnitInfo* t, int32_t x, int32_t y, int32_t z, uint8_t direction, int32_t owner) { return construct(t, x, y, z, direction, owner); }
ContainerInfo* container_info(ContainerInfo* t, int32_t x, int32_t y, int32_t z, uint8_t direction, int32_t owner) { return construct(t, x, y, z, direction, owner); }
ContainerInfo* empty_container_info(ContainerInfo* t) { return construct(t); }
BuildingInfo* building_info(BuildingInfo* t) { return construct(t); }
PubInfo* pub_info(PubInfo* t) { return construct(t); }
GroundMap* ground_map(GroundMap* t) { return construct(t); }
void release_thing_info(ThingInfo* t) { release_parts(t); }
void release_leader_info(LeaderInfo* t) { release_parts(t); }
void release_pub_info(PubInfo* t) { release_parts(t); }
Player* player(Player* p) { return construct(p); }
PolicePlayer* police_player(PolicePlayer* p) { return construct(p); }
Plan* empty_plan(Plan* p) { return construct(p); }
Plan* plan(Plan* p, int32_t target, int32_t detail, float motivation, bool fast) { return construct(p, target, detail, motivation, fast); }
template <const PlanKind& kKind> Plan* new_plan(void*) { return make_plan(kKind); }
template <const PlanKind& kKind> Plan* copied_plan(const Plan* p) { return copy_plan(kKind, p); }
template <auto Make> auto make(void*) { return Make(); }

MoveStep* step_of(MoveStep* s, const Thing* t, Move* m) { return fill_step(*s, t, m); }
// ---- the exported interface -----------------------------------------------------------------------------
// All functions work on the simulation that is running.
template <auto Fn> struct OnWorld;
template <class R, class... A, R (*Fn)(Logic*, A...)> struct OnWorld<Fn> { static R call(A... a) { return Fn(world(), a...); } };
template <class R, class... A, R (*Fn)(const Logic*, A...)> struct OnWorld<Fn> { static R call(A... a) { return Fn(world(), a...); } };
template <auto Fn> constexpr port::Binding on_world(addr where, const char* name) { return at<&OnWorld<Fn>::call, Cdecl>(where, name); }

bool logic_player(int32_t number) { add_player(world(), number); return true; }
bool logic_listener(Node* listener) { add_listener(world(), listener); return true; }
bool logic_resize(uint32_t width, uint32_t height) { resize_map(world(), width, height); return true; }
bool logic_create(int32_t width, int32_t height) { create_map(world(), width, height); return true; }
void destroy_info(ThingInfo* info) { base::destroy_object(info); }
void* debug_thing(int32_t number) { return world() ? world()->thing(number) : nullptr; }
Plan* current_plan(Plan* p) { return &p->current(); }
Plan* debug_plan(Unit* u) { return &u->plan.current(); }
addr debug_move(const Unit* u) { return u->move.value; }
addr move_of(int32_t number) {
    const Unit* const u = as<Unit>(world()->thing(number));
    return u ? u->move.value : 0;
}
int32_t thing_count() { return world()->thing_count; }
uint32_t frame() { return world()->time; }
int32_t player_param(int32_t player, int32_t which) {
    const Player* const p = world()->player(player);
    return p ? p->param(which) : 0;
}
EventItem* short_plan(int32_t i) { return i < int32_t(Logic::kSoon) ? world()->soon[i].get() : nullptr; }
EventItem* long_plan() { return world()->later.get(); }

// Orders: kinds with the same parameters share a function.
template <OrderKind kKind> OrderPackage* target_order(int32_t player, int32_t target, bool later, bool fast) { return pack_target_order(kKind, player, target, later, fast); }
template <OrderKind kKind> OrderPackage* place_order(int32_t player, int32_t x, int32_t y, bool later, bool fast) { return pack_place_order(kKind, player, x, y, later, fast); }
template <OrderKind kKind> OrderPackage* plain_order(int32_t player, bool later, bool fast) { return pack_order(kKind, player, later, fast); }
template <OrderKind kKind> OrderPackage* trade_order(int32_t player, int32_t first, int32_t second) { return pack_trade_order(kKind, player, first, second); }
template <OrderKind kKind> OrderPackage* house_order(int32_t player, int32_t house) { return pack_house_order(kKind, player, house); }
OrderPackage* cancel_order(int32_t player, bool later) { return pack_order(OrderKind::Cancel, player, later, false); }
OrderPackage* surrender_order(int32_t player) { return pack_order(OrderKind::Surrender, player, false, false); }
OrderPackage* leave_order(int32_t player, bool later, bool fast) { return pack_target_order(OrderKind::Leave, player, 0, later, fast); }
OrderPackage* group_order(int32_t player, int32_t leader) { return pack_target_order(OrderKind::AddToGroup, player, leader, false, false); }
template <OrderKind kKind> constexpr port::Binding target_at(addr where, const char* name) { return at<&target_order<kKind>, Cdecl>(where, name); }
template <OrderKind kKind> constexpr port::Binding place_at(addr where, const char* name) { return at<&place_order<kKind>, Cdecl>(where, name); }

bool grow_property_list(base::Array* properties, int32_t delta) {
    const int32_t requested = int32_t(uint32_t(properties->count) + uint32_t(delta));
    return properties->resize(requested, sizeof(base::Text));
}

constexpr port::Binding kProgramCopies[] = {
    port::bind<&grow_property_list>("hooligans", 0x487250, "PropertyList::grow"),
    port::bind<&Method<&PointList::release_storage>::call>("hooligans", 0x4b3ab0, "PointList::~PointList"),
    port::bind<&distance, Cdecl>("hooligans", 0x4b4850, "way_distance"),
};

constexpr port::Binding kInfo[] = {
    at<&thing_info>(0x1005ac40, "ThingInfo::construct"), at<&unit_info>(0x1005aca0, "UnitInfo::construct"), at<&container_info>(0x1005c450, "ContainerInfo::construct"),
    at<&empty_container_info>(0x1005c300, "ContainerInfo::construct_empty"), at<&building_info>(0x1005c690, "BuildingInfo::construct"), at<&pub_info>(0x1005c8a0, "PubInfo::construct"),
    at<&ground_map>(0x1005d420, "GroundMap::construct"),
    at<&make<&make_thing_info>>(0x10057890, "make_thing_info"), at<&make<&make_unit_info>>(0x10058150, "make_unit_info"), at<&make<&make_leader_info>>(0x100593a0, "make_leader_info"),
    at<&make<&make_container_info>>(0x10058cc0, "make_container_info"), at<&make<&make_shack_info>>(0x1005cb80, "make_shack_info"), at<&make<&make_ground_map>>(0x1005d240, "make_ground_map"),
    at<&release_thing_info>(0x1005cb10, "ThingInfo::release"), at<&release_leader_info>(0x1005c7f0, "LeaderInfo::release"), at<&release_pub_info>(0x1005caf0, "PubInfo::release"),
    method<&ThingInfo::add_wall>(0x1005bc20, "ThingInfo::AddWall"),
    method<&LeaderInfo::rename>(0x1005c830, "LeaderInfo::SetName"), method<&PubInfo::rename>(0x1005d880, "PubInfo::SetName"),
    at<&read<ContainerInfo, int32_t, &ContainerInfo::most>>(0x1005c100, "ContainerInfo::GetMaxItems"), at<&set_most>(0x1005c530, "ContainerInfo::SetMaxItems"),
    at<&content_count>(0x1005c560, "ContainerInfo::GetContainedCount"), at<&contents>(0x1005c660, "ContainerInfo::GetContainedIDs"),
    method<&ContainerInfo::content>(0x1005c670, "ContainerInfo::GetContainedID"), at<&is_full>(0x1005c540, "ContainerInfo::is_full"),
    at<&set_exit>(0x1005c570, "ContainerInfo::SetEntranceRel"), at<&relative_exit>(0x1005c590, "ContainerInfo::relative_exit"), at<&absolute_exit>(0x1005c5b0, "ContainerInfo::absolute_exit"),
    at<&add_content>(0x1005c5d0, "ContainerInfo::add_content"), at<&remove_content>(0x1005c610, "ContainerInfo::remove_content"),
    at<&is_suit_chick>(0x10059190, "BuildingInfo::is_suit_chick"),
    at<&take_waiting>(0x1005ca60, "PubInfo::take_waiting"), at<&add_waiting>(0x1005d810, "PubInfo::add_waiting"), at<&count_waiting>(0x1005d7a0, "PubInfo::CountAvailableHC"),
    at<&point>(0x1005d740, "GroundMap::GetPoint"), method<&GroundMap::add>(0x1005d6c0, "GroundMap::add"),
};
Weapon* weapon(Weapon* w, float health, float consciousness, int32_t execution, int32_t impact, float splash, int32_t range, bool uses_ammo, int32_t price, int32_t projectile, int32_t splash_kind) {
    return construct(w, health, consciousness, execution, impact, splash, range, uses_ammo, price, projectile, splash_kind);
}
WeaponTable* weapon_table(WeaponTable* t) { return construct(t); }
void end_weapon_table(WeaponTable* t) { end(t); }
PriceList* price_list(PriceList* p) { return construct(p); }
PriceList* end_price_list(PriceList* p, uint8_t flags) { return end(p, flags); }
constexpr port::Binding kWeapons[] = {
    at<&weapon>(0x1002bb80, "Weapon::construct"), at<&make<&make_default_weapon>>(0x1002b520, "make_default_weapon"), method<&Weapon::rename>(0x1002bbf0, "Weapon::rename"),
    at<&weapon_name>(0x1002bc60, "Weapon::name"), at<&reaches>(0x1002bc70, "Weapon::reaches"), at<&read<Weapon, bool, &Weapon::uses_ammo>>(0x1002bc90, "Weapon::uses_ammo"),
    at<&read<Weapon, int32_t, &Weapon::attack_range>>(0x1002bca0, "Weapon::attack_range"), at<&read<Weapon, int32_t, &Weapon::impact_time>>(0x1002bcb0, "Weapon::impact_time"),
    at<&read<Weapon, int32_t, &Weapon::projectile>>(0x1002bcc0, "Weapon::projectile"), at<&health_damage>(0x1002bcd0, "Weapon::health_damage"), at<&whole_damage>(0x1002bce0, "Weapon::whole_damage"),
    at<&consciousness_damage>(0x1002bcf0, "Weapon::consciousness_damage"), at<&splash_range>(0x1002bd00, "Weapon::splash_range"),
    at<&read<Weapon, int32_t, &Weapon::splash_kind>>(0x1002bd10, "Weapon::splash_kind"), at<&execution_time>(0x1002f780, "Weapon::execution_time"), at<&price>(0x100461e0, "Weapon::price"),
    at<&weapon_table>(0x10029b00, "WeaponTable::construct"), at<&end_weapon_table>(0x1002b300, "WeaponTable::end"), method<&WeaponTable::find>(0x1002b390, "WeaponTable::find"),
    method<&WeaponTable::number_of>(0x1002b450, "WeaponTable::number_of"),
    at<&price_list>(0x100298f0, "PriceList::construct"), at<&end_price_list>(0x10029910, "PriceList::end"), at<&fill>(0x10029950, "PriceList::fill"),
    method<&PriceList::unit_price>(0x10029a30, "PriceList::unit_price"), method<&PriceList::building_value>(0x10029a50, "PriceList::building_value"),
    method<&PriceList::building_factor>(0x10029a90, "PriceList::building_factor"),
};
bool police_loaded(PolicePlayer* p, void* stream) { return after_loading_police(p, stream); }
constexpr port::Binding kPlayers[] = {
    at<&player>(0x1002c420, "Player::construct"), at<&police_player>(0x1002be70, "PolicePlayer::construct"), at<&make<&make_player>>(0x1002c0e0, "make_player"),
    at<&make<&make_police_player>>(0x1002bd40, "make_police_player"), at<&start>(0x1002c790, "Player::start"), at<&start_police>(0x1002c0a0, "PolicePlayer::start"),
    at<static_cast<void (*)(Player*)>(&end)>(0x1002c840, "Player::end"), at<&after_loading>(0x1002c890, "Player::after_loading"), at<&police_loaded>(0x1002c050, "PolicePlayer::after_loading"),
    at<&count_unit>(0x1002cae0, "Player::count_unit"), at<&count_officer>(0x1002bfd0, "PolicePlayer::count_unit"),
    at<&select_group>(0x1002d6c0, "Player::select_group"), at<&select_only_group>(0x1002d080, "Player::select_only_group"), at<&deselect_group>(0x1002d490, "Player::deselect_group"),
    at<&select_officer>(0x1002bf40, "PolicePlayer::select_group"), at<&select_only_officer>(0x1002bf70, "PolicePlayer::select_only_group"),
    at<&deselect_officer>(0x1002bfa0, "PolicePlayer::deselect_group"),
    method<&Player::pay>(0x1002c9a0, "Player::pay"), method<&Player::money>(0x1002ca60, "Player::money"), method<&Player::leader_places>(0x1002ca80, "Player::leader_places"),
    method<&Player::leader_number>(0x1002caa0, "Player::leader_number"), at<&follow>(0x1002cf20, "Player::follow"), method<&Player::select_only>(0x1002cf50, "Player::select_only"),
    method<&Player::selected>(0x1002d2f0, "Player::selected"), method<&Player::select>(0x1002d340, "Player::select"), method<&Player::deselect>(0x1002d430, "Player::deselect"),
    at<&command>(0x1002d8b0, "Player::command"), at<&command_later>(0x1002d970, "Player::command_later"), at<&give_up>(0x1002da30, "Player::give_up"), at<&announce>(0x1002da40, "Player::announce"),
    method<static_cast<int32_t (Player::*)(int32_t) const>(&Player::param)>(0x1002dae0, "Player::param"), at<&params>(0x1002db00, "Player::params"),
    method<static_cast<void (Player::*)(int32_t, int32_t)>(&Player::add)>(0x1002db10, "Player::add"),
    method<static_cast<void (Player::*)(int32_t, int32_t)>(&Player::set)>(0x1002db80, "Player::set"),
    at<static_cast<void (*)(Player*, const Player*)>(&copy)>(0x1002dbe0, "Player::copy"),
    method<&Leader::adopt>(0x10015310, "Leader::adopt"), method<&Leader::forget>(0x100153e0, "Leader::forget"), method<&Leader::hand_out_dope>(0x10015270, "Leader::hand_out_dope"),
    method<&Leader::add_dope>(0x100152d0, "Leader::add_dope"), at<&rename_leader>(0x100152c0, "Leader::rename"),
};
void take_away(void*, Thing* t) { take_from_map(t); }
constexpr port::Binding kCombat[] = {
    at<static_cast<bool (*)(Logic*, Unit*, Weapon*, int32_t, int32_t)>(&use_weapon)>(0x1004f420, "use_weapon"), at<&weapon_goes_off>(0x1004f520, "weapon_goes_off"),
    at<&weapon_arrives>(0x1004f670, "weapon_arrives"), at<&damage>(0x1004fba0, "damage"), at<&hear_flirt>(0x1004ffb0, "hear_flirt"), at<&hear_chant>(0x10050180, "hear_chant"),
    at<&can_move>(0x100502c0, "can_move"), at<&collide>(0x10050300, "collide"), at<&leave_container>(0x100506d0, "leave_container"), at<&kick_door>(0x100507a0, "kick_door"),
    at<&enter_door>(0x10050890, "enter_door"), at<&burgle_door>(0x100509e0, "burgle_door"), at<&open_door>(0x10050b20, "open_door"),
};
constexpr port::Binding kWorld[] = {
    at<&notify::map>(0x1004e960, "notify::map"), at<&notify::created>(0x1004e880, "notify::created"), at<&notify::action>(0x1004e7e0, "notify::action"),
    at<&notify::entered>(0x1004ec80, "notify::entered"), at<&notify::left>(0x1004ed80, "notify::left"), at<&notify::sign>(0x1004f0a0, "notify::sign"),
    at<&notify::selected>(0x1004ea00, "notify::selected"), at<&notify::hit>(0x1004eaa0, "notify::hit"), at<&notify::impact>(0x1004ebe0, "notify::impact"),
    at<&notify::param>(0x1004ee20, "notify::param"), at<&notify::shot>(0x1004eec0, "notify::shot"), at<&notify::countdown>(0x1004f140, "notify::countdown"),
    at<&notify::data>(0x1004eb40, "notify::data"), at<&notify::opponent_objective>(0x1004f1e0, "notify::opponent_objective"), at<&notify::opponent_task>(0x1004f280, "notify::opponent_task"),
    at<&thing_at>(0x100545f0, "thing_at"), at<&thing_with_origin>(0x10054620, "thing_with_origin"), at<&free_number>(0x100545b0, "free_number"),
    at<&register_thing>(0x10054410, "register_thing"), at<&unregister_thing>(0x10054480, "unregister_thing"), at<&destroy_thing>(0x10052ed0, "destroy_thing"),
    at<&move_thing>(0x10052f90, "move_thing"), at<static_cast<bool (*)(Logic*, ThingInfo*, ThingInfo*)>(&enter)>(0x10053080, "enter"), at<static_cast<bool (*)(Logic*, ThingInfo*, int32_t, int32_t, int32_t, uint8_t)>(&leave)>(0x10053130, "leave"),
    at<&take_away>(0x10055ca0, "take_from_map"), at<&picture_name>(0x10051e70, "picture_name"),
    at<&add_player>(0x100550c0, "add_player"), method<&Logic::player>(0x100546a0, "Logic::player"), at<&player_count>(0x100546c0, "player_count"), at<&celebrate>(0x10055810, "celebrate"),
    at<&alert_around>(0x10054f10, "alert_around"), at<&alert>(0x10055040, "alert"), at<&show_sign>(0x10055090, "show_sign"), at<&show_police_sign>(0x100551e0, "show_police_sign"),
    at<&add_listener>(0x10055190, "add_listener"), at<&move_listeners>(0x10055790, "move_listeners"), at<&connect_border>(0x10055700, "connect_border"),
    at<&resize_map>(0x1004dec0, "resize_map"), at<&create_map>(0x1004e060, "create_map"), at<&replace_sectors>(0x1004df50, "replace_sectors"), at<&set_checkmark>(0x1004f320, "set_checkmark"),
    at<&announce_countdown>(0x1004de20, "announce_countdown"), at<&announce_everything>(0x1004dce0, "announce_everything"),
};
constexpr port::Binding kOrders[] = {
    at<&pack_order, Cdecl>(0x10055e20, "pack_order"), at<&pack_selection, Cdecl>(0x10055e70, "pack_selection"), at<&pack_group_selection, Cdecl>(0x10055ed0, "pack_group_selection"),
    at<&pack_place_order, Cdecl>(0x10055f30, "pack_place_order"), at<&pack_target_order, Cdecl>(0x10055f90, "pack_target_order"),
    at<&trade_order<OrderKind::Buy>, Cdecl>(0x10055ff0, "pack_buy"), at<&trade_order<OrderKind::BuyWhore>, Cdecl>(0x10056040, "pack_buy_whore"),
    at<&house_order<OrderKind::BuySuit>, Cdecl>(0x10056090, "pack_buy_suit"), at<&house_order<OrderKind::BuyPleasure>, Cdecl>(0x100560e0, "pack_buy_pleasure"),
    at<&trade_order<OrderKind::BuyPleasureUnit>, Cdecl>(0x10056130, "pack_buy_pleasure_unit"), at<&house_order<OrderKind::BuyDope>, Cdecl>(0x10056180, "pack_buy_dope"),
    at<&pack_leader_dope_order, Cdecl>(0x100561d0, "pack_buy_dope_leader"), at<&trade_order<OrderKind::GiveBeer>, Cdecl>(0x10056230, "pack_give_beer"),
    at<&house_order<OrderKind::Upgrade>, Cdecl>(0x10056280, "pack_upgrade"), at<&trade_order<OrderKind::UpgradeUnit>, Cdecl>(0x100562d0, "pack_upgrade_unit"),
    at<&trade_order<OrderKind::BuyAmmo>, Cdecl>(0x10056320, "pack_buy_ammo"),
    method<&OrderPackage::create>(0x1005b600, "OrderPackage::Create"), method<&OrderPackage::clear>(0x1005b660, "OrderPackage::Destroy"), at<&copy_package, Cdecl>(0x1005b490, "CopyOrderPackage"),
    at<&delete_package, Cdecl>(0x1005b570, "DeleteOrderPackage"), at<&accept_order, Cdecl>(0x1005b690, "AcceptOrder"), at<&carry_out>(0x100551a0, "carry_out"),
    at<&unpack>(0x10056370, "Order::unpack"), at<&unpack_selection>(0x100565e0, "SelectionOrder::unpack"), at<&unpack_group_selection>(0x10056660, "GroupSelectionOrder::unpack"),
    at<&unpack_place>(0x100566f0, "PlaceOrder::unpack"), at<&unpack_target>(0x10056a30, "TargetOrder::unpack"), at<&unpack_house>(0x10057460, "HouseOrder::unpack"),
    at<&unpack_trade>(0x10057690, "TradeOrder::unpack"), at<&unpack_pub>(0x100577e0, "PubOrder::unpack"), at<&unpack_leader_dope>(0x10057300, "LeaderDopeOrder::unpack"),
    at<&plan_of>(0x100563a0, "Order::plan"), at<&plan_of_place>(0x10056730, "PlaceOrder::plan"), at<&plan_of_target>(0x10056b60, "TargetOrder::plan"),
    at<&command_units>(0x10056580, "Order::carry_out"), at<&change_selection>(0x10056620, "SelectionOrder::carry_out"), at<&change_group_selection>(0x100566a0, "GroupSelectionOrder::carry_out"),
    at<&command_units_at_target>(0x10056a70, "TargetOrder::carry_out"), at<&hire>(0x10057010, "hire"), at<&give_beer>(0x10057810, "give_beer"), at<&buy_whore>(0x10057070, "buy_whore"),
    at<&buy_suit>(0x100570d0, "buy_suit"), at<&buy_pleasure>(0x10057120, "buy_pleasure"), at<&buy_pleasure_unit>(0x10057190, "buy_pleasure_unit"), at<&buy_dope>(0x10057220, "buy_dope"),
    at<&buy_dope_leader>(0x10057340, "buy_dope_leader"), at<&buy_ammo>(0x10057490, "buy_ammo"), at<&upgrade>(0x100575b0, "upgrade"), at<&upgrade_unit>(0x100576c0, "upgrade_unit"),
};
#define PLAN(name, created, copied) at<&new_plan<plans::k##name>>(created, "make_plan" #name), at<&copied_plan<plans::k##name>>(copied, "copy_plan" #name)
constexpr port::Binding kPlans[] = {
    at<&empty_plan>(0x100203d0, "Plan::construct_empty"), at<&plan>(0x10020420, "Plan::construct"), at<&copy_task>(0x100206c0, "Plan::copy_task"), at<&same_task>(0x100206f0, "Plan::same_task"),
    at<&set_parent>(0x100203b0, "Plan::set_parent"), at<&delete_parts>(0x100204f0, "Plan::delete_parts"), at<&put_last>(0x10020520, "Plan::put_last"), at<&put_behind>(0x10020540, "Plan::put_behind"),
    at<&add_sub_plan>(0x10020560, "Plan::add_sub_plan"), at<&add_first_sub_plan>(0x100205a0, "Plan::add_first_sub_plan"), at<&current_plan>(0x100205e0, "Plan::current"),
    at<&end_sub_plan>(0x10020600, "Plan::end_sub_plan"), at<&count_down>(0x10021a80, "Plan::count_down"), at<&add_plan>(0x10010890, "Unit::add_plan"),
    PLAN(None, 0x1001fdc0, 0x10020620), PLAN(Leave, 0x10021800, 0x10007330), PLAN(GotoThing, 0x100209e0, 0x10008030), PLAN(Jailed, 0x10024030, 0x10009980), PLAN(BringIn, 0x10023f10, 0x100098f0),
    PLAN(Arrested, 0x10023de0, 0x10009870), PLAN(Attack, 0x10020be0, 0x10009f20), PLAN(FuckOff, 0x100208f0, 0x10009ea0), PLAN(Goto, 0x100207f0, 0x1000a9a0), PLAN(Ambient, 0x10024130, 0x1000ab20),
    PLAN(Shop, 0x100253d0, 0x1000cee0), PLAN(Enter, 0x100213d0, 0x1000ce60), PLAN(Flee, 0x10021ca0, 0x10010320), PLAN(Patrol, 0x10020ae0, 0x10010f20), PLAN(LootInside, 0x10021710, 0x100141c0),
    PLAN(Hold, 0x10020720, 0x10015760), PLAN(JoinRave, 0x10022eb0, 0x10016020), PLAN(AttackShoot, 0x10020ce0, 0x10016a30), PLAN(PickUpBrick, 0x100252d0, 0x10017dc0),
    PLAN(ThrowBrick, 0x10020e60, 0x10018bd0), PLAN(Out, 0x100256f0, 0x10018e00), PLAN(Chant, 0x10021900, 0x10018d80), PLAN(ThrowTurret, 0x10020f60, 0x10020ff0),
    PLAN(ThrowInside, 0x100211c0, 0x10021250), PLAN(Loot, 0x100214d0, 0x10021560), PLAN(Group, 0x10021a90, 0x10021b20), PLAN(Panic, 0x10021da0, 0x10021e30), PLAN(Bored, 0x10021fb0, 0x10022040),
    PLAN(Spawn, 0x100221c0, 0x10022250), PLAN(Bomb, 0x10022420, 0x100224b0), PLAN(Berserk, 0x10022680, 0x10022710), PLAN(Baricade, 0x100228a0, 0x10022930), PLAN(Burgle, 0x10022c50, 0x10022ce0),
    PLAN(Rave, 0x10022fc0, 0x10023050), PLAN(Hijack, 0x10023210, 0x100232a0), PLAN(Flirt, 0x10023470, 0x10023500), PLAN(ThrowMolotov, 0x100236c0, 0x10023750),
    PLAN(ThrowMolotovPlace, 0x10023920, 0x100239b0), PLAN(GetDope, 0x10023b80, 0x10023c10), PLAN(InvestigateAlarm, 0x10024210, 0x100242a0), PLAN(InvestigateUnit, 0x10024470, 0x10024500),
    PLAN(Cordon, 0x100246d0, 0x10024760), PLAN(Charge, 0x10024930, 0x100249c0), PLAN(StandBy, 0x10024b90, 0x10024c20), PLAN(Assistance, 0x10024df0, 0x10024e80), PLAN(TearGas, 0x10025070, 0x10025100),
    PLAN(RunAway, 0x100254c0, 0x10025550),
    at<&berserk>(0x10022890, "step::berserk"), at<static_cast<Step*>(&leave)>(0x100218d0, "step::leave"), at<&go_to_thing>(0x10020ab0, "step::go_to_thing"),
    at<&jailed>(0x10024100, "step::jailed"), at<&bring_in>(0x10023fe0, "step::bring_in"), at<&arrest>(0x10023eb0, "step::arrest"), at<&attack>(0x10020cb0, "step::attack"),
    at<&fuck_off>(0x100209c0, "step::fuck_off"), at<&go>(0x100208c0, "step::go"), at<&ambient>(0x10024200, "step::ambient"), at<&shop>(0x100254a0, "step::shop"),
    at<static_cast<Step*>(&enter)>(0x100214a0, "step::enter"), at<&flee>(0x10021d70, "step::flee"), at<&patrol>(0x10020bb0, "step::patrol"), at<&loot_inside>(0x100217e0, "step::loot_inside"),
    at<&join_rave>(0x10022f80, "step::join_rave"), at<&attack_shoot>(0x10020db0, "step::attack_shoot"), at<&pick_up_brick>(0x100253a0, "step::pick_up_brick"),
    at<&throw_brick>(0x10020f30, "step::throw_brick"), at<static_cast<Step*>(&walk_out)>(0x10025840, "step::walk_out"), at<&chant>(0x10021a50, "step::chant"), at<&throw_turret>(0x10021170, "step::throw_turret"),
    at<&loot>(0x100216e0, "step::loot"), at<&spawn>(0x100223d0, "step::spawn"), at<&bomb>(0x10022630, "step::bomb"), at<&baricade>(0x10022c00, "step::baricade"), at<&burgle>(0x10022e60, "step::burgle"),
    at<&rave>(0x100231d0, "step::rave"), at<&hijack>(0x10023420, "step::hijack"), at<&flirt>(0x10023680, "step::flirt"), at<&throw_molotov>(0x100238d0, "step::throw_molotov"),
    at<&throw_molotov_place>(0x10023b30, "step::throw_molotov_place"), at<&get_dope>(0x10023d90, "step::get_dope"), at<&investigate_alarm>(0x10024420, "step::investigate_alarm"),
    at<&investigate_unit>(0x10024680, "step::investigate_unit"), at<&cordon>(0x100248e0, "step::cordon"), at<&charge>(0x10024b40, "step::charge"), at<&stand_by>(0x10024da0, "step::stand_by"),
    at<&assist>(0x10025000, "step::assist"), at<&tear_gas>(0x10025280, "step::tear_gas"), at<&run_away>(0x100256d0, "step::run_away"),
};
constexpr port::Binding kPlanning[] = {
    at<&plan_way>(0x10010c90, "Unit::plan_way"), at<&expand_plan>(0x10010910, "Unit::expand_plan"), at<&expand_police_plan>(0x1000a250, "Police::expand_plan"),
    at<&expand_riot_plan>(0x10007df0, "RiotOfficer::expand_plan"), at<&take_plan>(0x10010600, "Unit::take_plan"), at<&step_of>(0x10001a20, "MoveStep::construct"),
};
constexpr port::Binding kInterface[] = {
    at<&logic_player, Cdecl>(0x1005a130, "LogicPlayer"), at<&logic_listener, Cdecl>(0x1005a150, "LogicListener"), at<&logic_resize, Cdecl>(0x1005a2b0, "LogicResize"),
    at<&logic_create, Cdecl>(0x1005a2d0, "LogicCreate"), at<&destroy_info, Cdecl>(0x1005ad30, "DestroyThingInfo"), on_world<&destroy_thing>(0x1005ad80, "DestroyThing"),
    on_world<&move_thing>(0x1005ada0, "MoveThing"), on_world<static_cast<bool (*)(Logic*, ThingInfo*, ThingInfo*)>(&enter)>(0x1005add0, "EnterThing"),
    on_world<static_cast<bool (*)(Logic*, ThingInfo*, int32_t, int32_t, int32_t, uint8_t)>(&leave)>(0x1005adf0, "LeaveThing"),
    at<&debug_thing, Cdecl>(0x1005d8f0, "DebugGetThing"), at<&move_of, Cdecl>(0x1005d920, "GetCurrMove"), at<&debug_plan, Cdecl>(0x1005d970, "DebugGetPlan"),
    at<&debug_move, Cdecl>(0x1005d980, "DebugGetCurrMove"), at<&thing_count, Cdecl>(0x1005d990, "GetThingCount"), at<&frame, Cdecl>(0x1005d9b0, "GetFrame"),
    at<&unit_cost, Cdecl>(0x1005d9c0, "GetUnitCost"), at<&unit_armour, Cdecl>(0x1005d9f0, "GetUnitArmor"), at<&weapon_health_damage, Cdecl>(0x1005da80, "GetWeaponHealthDamage"),
    at<&weapon_consciousness_damage, Cdecl>(0x1005dac0, "GetWeaponConsDamage"), at<&weapon_cost, Cdecl>(0x1005db00, "GetWeaponCost"), at<&beer_price, Cdecl>(0x1005db70, "GetBeerSlider"),
    at<&dope_cost, Cdecl>(0x1005db80, "GetDopeCost"), at<&full_ammo_cost, Cdecl>(0x1005db90, "AmmoCost()"), at<&ammo_cost, Cdecl>(0x1005dba0, "AmmoCost"),
    on_world<&connect_border>(0x1005dc50, "ConnectBorderToBaricade"), at<&player_param, Cdecl>(0x1005dcd0, "GetPlayerParam"), on_world<&player_count>(0x1005dd00, "GetPlayerCount"),
    at<&short_plan, Cdecl>(0x1005e100, "GetShortPlan"), at<&long_plan, Cdecl>(0x1005e120, "GetLongPlan"),
    at<&pack_selection, Cdecl>(0x1005ae80, "GenerateSelectionOrder"), at<&pack_group_selection, Cdecl>(0x1005aea0, "GenerateGroupSelectionOrder"),
    place_at<OrderKind::Goto>(0x1005aec0, "GenerateGotoOrder"), place_at<OrderKind::Patrol>(0x1005aef0, "GeneratePatrollOrder"), target_at<OrderKind::GotoThing>(0x1005af20, "GenerateGotoThingOrder"),
    target_at<OrderKind::Attack>(0x1005af40, "GenerateAttackOrder"), target_at<OrderKind::AttackShoot>(0x1005af60, "GenerateAttackShootOrder"),
    target_at<OrderKind::ThrowBrick>(0x1005af80, "GenerateThrowBrickOrder"), target_at<OrderKind::Enter>(0x1005afa0, "GenerateEnterOrder"), target_at<OrderKind::Leave>(0x1005afc0, "GenerateLeaveOrder"),
    at<&leave_order, Cdecl>(0x1005afe0, "GenerateLeaveOrder(3)"), target_at<OrderKind::Loot>(0x1005b000, "GenerateLootOrder"), target_at<OrderKind::ThrowTurret>(0x1005b020, "GenerateThrowTurretOrder"),
    at<&plain_order<OrderKind::Chant>, Cdecl>(0x1005b040, "GenerateChantOrder"), at<&cancel_order, Cdecl>(0x1005b060, "GenerateCancelOrder"), target_at<OrderKind::Hijack>(0x1005b080, "GenerateHijackOrder"),
    place_at<OrderKind::Bomb>(0x1005b0a0, "GenerateBombOrder"), target_at<OrderKind::Flirt>(0x1005b0d0, "GenerateFlirtOrder"), target_at<OrderKind::ThrowMolotov>(0x1005b0f0, "GenerateThrowMolotovOrder"),
    place_at<OrderKind::ThrowMolotovPlace>(0x1005b110, "GenerateThrowMolotovPlaceOrder"), at<&plain_order<OrderKind::Rave>, Cdecl>(0x1005b140, "GenerateRaveOrder"),
    target_at<OrderKind::Burgle>(0x1005b160, "GenerateBurgleOrder"), at<&group_order, Cdecl>(0x1005b180, "GenerateAddToGroupOrder"), target_at<OrderKind::GetDope>(0x1005b1a0, "GenerateGetDopeOrder"),
    place_at<OrderKind::Baricade>(0x1005b1c0, "GenerateBaricadeOrder"), at<&house_order<OrderKind::BuyDope>, Cdecl>(0x1005b1f0, "GenerateBuyDopeSelectionOrder"),
    at<&pack_leader_dope_order, Cdecl>(0x1005b210, "GenerateBuyDopeLeaderOrder"), at<&trade_order<OrderKind::Buy>, Cdecl>(0x1005b230, "GenerateBuyOrder"),
    at<&trade_order<OrderKind::BuyWhore>, Cdecl>(0x1005b250, "GenerateBuyWhoreOrder"), at<&house_order<OrderKind::BuySuit>, Cdecl>(0x1005b270, "GenerateBuySuitOrder"),
    at<&house_order<OrderKind::BuyPleasure>, Cdecl>(0x1005b290, "GenerateBuyPleasureSelectionOrder"), at<&trade_order<OrderKind::BuyPleasureUnit>, Cdecl>(0x1005b2b0, "GenerateBuyPleasureUnitOrder"),
    at<&trade_order<OrderKind::BuyAmmo>, Cdecl>(0x1005b2d0, "GenerateBuyAmmoUnitOrder"), at<&house_order<OrderKind::Upgrade>, Cdecl>(0x1005b2f0, "GenerateUpgradeSelectionOrder"),
    at<&trade_order<OrderKind::UpgradeUnit>, Cdecl>(0x1005b310, "GenerateUpgradeUnitOrder"), at<&trade_order<OrderKind::GiveBeer>, Cdecl>(0x1005b330, "GenerateGiveBeerOrder"),
    place_at<OrderKind::Arrest>(0x1005b350, "GenerateArrestOrder"), target_at<OrderKind::InvestigateAlarm>(0x1005b380, "GenerateInvestigateAlarmOrder"),
    target_at<OrderKind::InvestigateUnit>(0x1005b3a0, "GenerateInvestigateUnitOrder"), place_at<OrderKind::Cordon>(0x1005b3c0, "GenerateCordonOrder"),
    place_at<OrderKind::Charge>(0x1005b3f0, "GenerateChargeOrder"), place_at<OrderKind::TearGas>(0x1005b420, "GenerateTearGasOrder"),
    target_at<OrderKind::Assistance>(0x1005b450, "GenerateAssistanceOrder"), at<&surrender_order, Cdecl>(0x1005b470, "GenerateSurrenderOrder"),
};

constexpr addr kWorldVariable = 0x100c4188, kThingsWorldVariable = 0x100c2174, kThingsMapVariable = 0x100c2170, kCompareNumbers = 0x100045b0;
constexpr addr kMoveTables[] = {0x100c2178, 0x100c15b8, 0x100c12a0, 0x100c1b28}; // variables, in the order of MoveTable
// Virtual tables in the order of Table.
constexpr addr kTables[] = {
    0x10091c0c, 0x10091aa4, 0x1009229c, 0x10088c0c, 0x1008d83c, 0x1008d6c4, 0x1008d50c, 0x10091dbc, 0x10091fcc, 0x1008a704, 0x10086c5c, 0x1008d534, 0x100921dc,
    0x100921bc, 0x1009211c, 0x1009214c, 0x1009215c, 0x1009213c, 0x1009212c, 0x100921ac, 0x1009219c, 0x100921cc, 0x1009218c, 0x1009220c, 0x100921fc, 0x100921ec,
    0x1009216c, 0x1009217c, 0x1008b64c, 0x10086e8c, 0x10086a1c, 0x1008c97c, 0x10086adc, 0x10089804, 0x1008bf14, 0x1008be4c, 0x1008bd84, 0x1008bbf4, 0x1008695c,
    0x1008bff4, 0x1008a1ac, 0x1008c7ec, 0x1008c724, 0x100873d4, 0x10087494, 0x1008c254, 0x10086b9c, 0x1008c4ac, 0x10086dcc, 0x10086474, 0x1008ba5c, 0x1008c18c,
    0x10088da4, 0x1008c594, 0x1008c65c, 0x1008689c, 0x10089464, 0x10085eac, 0x1008b96c, 0x10088264, 0x1008a0e4, 0x1008bb2c, 0x10087554, 0x10089f64, 0x1008c0c4,
    0x1008cb1c, 0x10087314, 0x1008bcbc, 0x1008c8b4, 0x1008ca44, 0x1008a024, 0x1008b89c, 0x1008c31c, 0x1008c3e4, 0x1008b7d4,
    0x10084264, 0x100842e4, 0x10084364, 0x100843e4, 0x10084464, 0x100844e4, 0x10084564, 0x100845e4, 0x10084664, 0x100846e4, 0x10084764, 0x100847e4, 0x10084864, 0x100848e4, 0x10084964, 0x100849e4,
    0x10084a64, 0x10084ae4, 0x10084b64, 0x10084be4, 0x10084c64, 0x10084ce4, 0x10084d64, 0x10084de4, 0x10084014, 0x10084094, 0x10084114, 0x10084194,
    0x1008cc1c, 0x1008cd94, 0x1008504c, 0x10084e74, 0x1008597c, 0x10085224, 0x10085b34, 0x10085cec, 0x10085f7c, 0x100853dc, 0x10085734, 0x1008557c, 0x1008571c,
    0x10092844, 0x100870bc, 0x10087084, 0x10089cbc, 0x10089c84, 0x10087fc4, 0x10087f8c, 0x10088ebc, 0x10088e84, 0x100891c4, 0x1008918c, 0x10087674, 0x1008763c,
    0x10087994, 0x1008795c, 0x10087c9c, 0x10087c64, 0x1008838c, 0x10088354, 0x1008991c, 0x100898e4, 0x1008896c, 0x10088934, 0x100865bc, 0x10086584, 0x1008619c,
    0x10086164, 0x10089574, 0x1008953c, 0x10088674, 0x1008863c, 0x1008a2b4, 0x1008790c, 0x10086444, 0x100888dc, 0x1008a28c, 0x1008a274, 0x1008ae1c, 0x1008ac94,
    0x1008ac7c, 0x1008afe4, 0x1008ae5c, 0x1008ae44, 0x1008ae3c, 0x1008b1a4, 0x1008b01c, 0x1008b004, 0x1008ac04, 0x1008aaa4, 0x1008b454, 0x1008b1fc, 0x1008b1c4,
    0x1008d21c, 0x1008d0bc, 0x1008d0a4, 0x1008cf24, 0x1008d23c, 0x1008a584, 0x1008a92c, 0x1008a494, 0x1008a814, 0x1008a314, 0x1008a384, 0x100917cc, 0x1008d3cc,
    0x1008d47c, 0x1009288c, 0x1009293c, 0x10092a4c, 0x10092b24, 0x10092be4, 0x10092c74, 0x1008b514
};
static_assert(std::size(kTables) == size_t(Table::Count));
} // namespace

Logic* world() {
    static const addr variable = port::place("logix", kWorldVariable);
    return guest::ref<Ptr<Logic>>(variable).get();
}
Logic* things_world() {
    static const addr variable = port::place("logix", kThingsWorldVariable);
    return guest::ref<Ptr<Logic>>(variable).get();
}
void set_world(Logic* l) {
    static const addr variable = port::place("logix", kWorldVariable);
    guest::ref<Ptr<Logic>>(variable) = {guest::to_guest(l)};
}
void use_world(Map* m, Logic* l) {
    guest::ref<Ptr<Map>>(port::place("logix", kThingsMapVariable)) = {guest::to_guest(m)};
    guest::ref<Ptr<Logic>>(port::place("logix", kThingsWorldVariable)) = {guest::to_guest(l)};
}
Map* things_map() {
    static const addr variable = port::place("logix", kThingsMapVariable);
    return guest::ref<Ptr<Map>>(variable).get();
}
Ptr<Objects<GameObject>>& move_table(MoveTable which) {
    static const addr base = port::place("logix", 0x10000000);
    return guest::ref<Ptr<Objects<GameObject>>>(kMoveTables[size_t(which)] - 0x10000000 + base);
}
addr table(Table t) {
    static const addr base = port::place("logix", 0x10000000);
    return kTables[size_t(t)] - 0x10000000 + base;
}
addr compare_numbers() {
    static const addr function = port::place("logix", kCompareNumbers);
    return function;
}

std::span<const port::Binding> bindings() {
    static const std::vector<port::Binding> all = [] {
        std::vector<port::Binding> v;
        for (const std::span<const port::Binding> part : {std::span<const port::Binding>(kInfo), std::span<const port::Binding>(kWeapons), std::span<const port::Binding>(kPlayers),
                 std::span<const port::Binding>(kWorld), std::span<const port::Binding>(kCombat), std::span<const port::Binding>(kOrders), std::span<const port::Binding>(kPlans), std::span<const port::Binding>(kInterface), std::span<const port::Binding>(kPlanning), unit_bindings(), way_bindings(), record_bindings(), object_bindings(),
                 std::span<const port::Binding>(kProgramCopies), character_bindings(), saving_bindings()})
            v.insert(v.end(), part.begin(), part.end());
        return v;
    }();
    return all;
}
} // namespace hgn::logic
