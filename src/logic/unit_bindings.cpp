// Where the functions of things, units and the map sit in Logix.dll.
#include "logic/bind.h"
#include "logic/info.h"
#include "logic/moves.h"
#include "logic/things.h"
#include "logic/ways.h"
#include "logic/world.h"
#include <vector>

namespace hgn::logic {
namespace {
// ---- small functions ------------------------------------------------------------------------------------
template <MoveTable kTable> Move* move_of(void*, int32_t n) { return static_cast<Move*>((*move_table(kTable))[n]); }
template <int32_t kMove> int32_t always(Unit*, int32_t, int32_t) { return kMove; }
int32_t never(Unit*, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) { return kNoMove; }
void set_picture(Thing* t, int32_t picture) { t->info->picture = picture; }
void goal(const Unit* u, int32_t* x, int32_t* y) { *x = u->goal_x; *y = u->goal_y; }
void add_ammo(Unit* u, int32_t n) { u->unit().ammo += n; }
void set_ammo(Unit* u, int32_t n) { u->unit().ammo = n; }
int32_t ammo(const Unit* u) { return u->unit().ammo; }
template <uint32_t kBits> void set_status(Unit* u) { u->info->status |= kBits; }
template <uint32_t kBits> void clear_status(Unit* u) { u->info->status &= ~kBits; }
bool has_cup(const Unit* u) { return u->info->status & status::kHasCup; }
void calm_down(Unit* u, uint32_t) { calm(u); }
void scare_silently(Unit* u, float fear, uint32_t, uint32_t) { scare(u, fear, 0); }
double heat(const Unit* u) { return double(u->unit().anger) * 0.7f - double(-0.7f); }
double attitude_value(Unit* u, int32_t thing) { return attitude(u, thing); }
int32_t dodge_thing(Unit* u, float motivation, int32_t thing, bool fast) { return dodge(u, motivation, thing, fast); }
bool stands_on_bricks(const Unit* u) { return things_map()->strategy->cell(u->info->x, u->info->y) & KnowledgeMap::kBricks; }
void set_most(ContainerThing* c, int32_t most) { c->inside().most = most; }
void exit_of(const ContainerThing* c, int32_t* x, int32_t* y) { absolute_exit(&c->inside(), x, y); }
bool has_room(const ContainerThing* c, Thing*) { return c->inside().contents.count < c->inside().most; }
int32_t occupants(const ContainerThing* c) { return c->people->count; }
CarKind kind_of(const Car* c) { return c->kind(); }
int32_t distance_between(int32_t ax, int32_t ay, int32_t bx, int32_t by) { return distance(ax, ay, bx, by); }

int32_t brain_seen(const Brain* b, int32_t i) { return b->seen(i); }
const Notice* brain_notice(const Brain* b, int32_t i) { return b->notice(i); }
void forget_notices(Brain* b) { b->notice_count = 0; }
void set_wait(Brain* b, uint8_t steps) { b->wait = steps; }
void see(Brain* b, int32_t thing) { b->in_sight.append(thing); }
void brain_noticed(Brain* b, int32_t thing, uint32_t what, float strength) { notice(unit_of(b), thing, what, strength); }
void look(Brain* b) { look_around(unit_of(b)); }

KnowledgeMap* cells(const Map* m) { return m->strategy.get(); }
bool uses_knowledge(Map* m, uint32_t) {
    m->finder->use(m->strategy.get());
    return true;
}
template <uint32_t kBit> bool cell_bit(const KnowledgeMap* m, int32_t x, int32_t y) { return m->cell(x, y) & kBit; }

template <UnitClass kClass, float Character::*Factor> double factor(const Unit*) { return character(kClass).*Factor; }
template <UnitClass kClass> void add_character(std::vector<port::Binding>& v, addr temper, addr timidity, addr thirst, addr craving, addr endurance) {
    v.push_back(at<&factor<kClass, &Character::temper>>(temper, "Character::temper"));
    v.push_back(at<&factor<kClass, &Character::timidity>>(timidity, "Character::timidity"));
    v.push_back(at<&factor<kClass, &Character::thirst>>(thirst, "Character::thirst"));
    v.push_back(at<&factor<kClass, &Character::craving>>(craving, "Character::craving"));
    v.push_back(at<&factor<kClass, &Character::endurance>>(endurance, "Character::endurance"));
}

using UnitStep = void (*)(Unit*);
constexpr port::Binding kUnits[] = {
    at<&move_of<MoveTable::Units>>(0x1000bf70, "Unit::move_at"), at<&goal>(0x1000bf90, "Unit::goal"), at<static_cast<UnitStep>(&release)>(0x1000bfb0, "Unit::release"),
    at<static_cast<void (*)(Unit*, int32_t)>(&make_info)>(0x1000bfd0, "Unit::make_info"), at<&weapon_in_hand>(0x1000c0c0, "Unit::weapon_in_hand"), at<&fist>(0x1000c0f0, "Unit::fist"),
    at<static_cast<Weapon* (*)(const Unit*)>(&kick)>(0x1000c120, "Unit::kick"), at<&set_picture>(0x1000c140, "Unit::set_picture"), at<&set_picture>(0x10005730, "Thing::set_picture"),
    at<static_cast<bool (*)(Unit*)>(&step)>(0x1000c150, "Unit::step"), at<static_cast<bool (*)(Unit*, float)>(&hurt)>(0x1000c4c0, "Unit::hurt"), at<&daze>(0x1000c4f0, "Unit::daze"),
    at<&drink>(0x1000c5d0, "Unit::drink"), at<&begin_move>(0x1000c620, "Unit::begin_move"), at<&add_ammo>(0x1000c890, "Unit::add_ammo"), at<&set_ammo>(0x1000c8a0, "Unit::set_ammo"),
    at<&breathe_gas>(0x1000c8b0, "Unit::breathe_gas"), at<&ammo>(0x1000c8e0, "Unit::ammo"), at<&use_ammo>(0x1000c8f0, "Unit::use_ammo"), at<&look>(0x1000c910, "Unit::look"),
    at<&answer_notices>(0x1000c920, "Unit::answer_notices"), at<&get_bored>(0x1000cb60, "Unit::get_bored"), at<&find_other_door>(0x1000cf80, "Unit::find_other_door"),
    at<static_cast<UnitStep>(&die)>(0x1000d110, "Unit::die"), at<&decide>(0x1000d1a0, "Unit::decide"), at<&sober_up>(0x1000d1e0, "Unit::sober_up"), at<&feel>(0x1000d380, "Unit::feel"),
    at<&die_for_player>(0x1000d6a0, "Unit::die_for_player"), at<&follow_plan>(0x1000d6e0, "Unit::follow_plan"), at<&forget_move>(0x1000d7f0, "Unit::forget_move"),
    at<&balance_around>(0x1000d810, "Unit::balance_around"), at<&look_around>(0x1000d930, "Unit::look_around"), at<&rate_directions>(0x1000ddb0, "Unit::rate_directions"),
    at<&strength>(0x1000e000, "Unit::strength"), at<&attitude_value>(0x1000e030, "Unit::attitude"), at<&distance_to_thing, Cdecl>(0x1000e0b0, "distance_to_thing"),
    at<&distance_between, Cdecl>(0x1000e130, "distance"), at<&direction_to_thing, Cdecl>(0x1000e160, "direction_to_thing"), at<&direction_to, Cdecl>(0x1000e200, "direction_to"),
    at<&remember>(0x1000e270, "Unit::remember"), at<&walk_to_thing>(0x1000e2f0, "Unit::walk_to_thing"), at<&nearest_cell, Cdecl>(0x1000e3d0, "nearest_cell"),
    at<&walk_towards>(0x1000e720, "Unit::walk_towards"), at<&step_aside>(0x1000ecd0, "Unit::step_aside"), at<&flee_from>(0x1000ef50, "Unit::flee_from"), at<&walk_away>(0x1000f000, "Unit::walk_away"),
    at<&dodge_thing>(0x1000f110, "Unit::dodge"), at<&walk_in>(0x1000f4f0, "Unit::walk_in"), at<static_cast<int32_t (*)(Unit*, float, int32_t, bool)>(&walk_out)>(0x1000f630, "Unit::walk_out"),
    at<&always<kNoMove>>(0x1000f7a0, "Unit::no_move"), at<&never>(0x1000f7b0, "Unit::no_move(5)"), at<&walk_off_the_map>(0x1000f7c0, "Unit::walk_off_the_map"),
    at<&follow_officer>(0x1000f870, "Unit::follow_officer"), at<&walk_to_jail>(0x1000f9c0, "Unit::walk_to_jail"), at<&give_up_plan>(0x1000fa50, "Unit::give_up_plan"),
    at<&set_inside>(0x1000fb60, "Unit::set_inside"), at<&react>(0x1000fc00, "Unit::react"), at<&idle>(0x100103a0, "Unit::idle"), at<&go_first>(0x10010540, "Unit::go_first"),
    at<&become_prisoner>(0x10010560, "Unit::become_prisoner"), at<&cancel_plans>(0x100108e0, "Unit::cancel_plans"), at<&calm_down>(0x10010bd0, "Unit::calm"), at<&scare>(0x10010bf0, "Unit::scare"),
    at<&scare_silently>(0x10010c50, "Unit::scare_silently"), at<&clear_status<status::kHasCup>>(0x10010fa0, "Unit::lose_cup"), at<&has_cup>(0x10010fb0, "Unit::has_cup"),
    at<&set_status<status::kHasCup>>(0x10010fc0, "Unit::take_cup"), at<&clear_status<status::kHasBrick>>(0x10010fd0, "Unit::lose_brick"), at<&hesitate>(0x100110f0, "Unit::hesitate"),
    at<&stands_on_bricks>(0x10011160, "Unit::stands_on_bricks"), at<&throw_brick_at>(0x100190d0, "Unit::throw_brick_at"), at<&rob>(0x10011180, "Unit::rob"), at<&heat>(0x100111d0, "Unit::heat"),
    at<&set_status<status::kNeverBored>>(0x100111f0, "Unit::never_bored"),
    at<&brain_seen>(0x10064370, "Brain::seen"), at<&brain_notice>(0x10064390, "Brain::notice"), at<&forget_notices>(0x10063ff0, "Brain::forget_notices"), at<static_cast<void (*)(Brain*)>(&end)>(0x10063f50, "Brain::end"),
    at<&see>(0x10064050, "Brain::see"), at<&set_wait>(0x10064090, "Brain::set_wait"), at<&brain_noticed>(0x100640b0, "Brain::noticed"), at<&think_at_once>(0x10064110, "Brain::think_at_once"),
    at<&think>(0x10064230, "Brain::think"),
};
// ---- moves ----------------------------------------------------------------------------------------------
template <const MoveKind& kKind> Move* new_move(Move* m) { return construct(m, kKind); }
void set_name(Move* m, const char* name) {
    m->name.clear();
    m->name.append(name);
}
void set_duration(Move* m, int32_t kind, uint8_t steps) { m->durations[kind < kUnitKinds ? kind : 0] = steps; }
void set_all_durations(Move* m, uint8_t steps) { std::memset(m->durations, steps, sizeof m->durations); }
void set_diagonal(DiagonalMove* m, int32_t kind, uint8_t steps) { m->diagonal[kind < kUnitKinds ? kind : 0] = steps; }
bool always_possible(Move*, Thing*, Logic*) { return true; }

using Steps = const int32_t (&)[8];
template <Steps kStep> int32_t stride(const Move* m, uint8_t d) { return kStep[d] * m->cells; }
template <Steps kStep> int32_t push_step(const Push* m, uint32_t) { return kStep[m->direction]; }
template <Steps kStep> int32_t car_right(void*, uint8_t d) { return kStep[d] + kStep[d % 2 ? (d + 1) % 8 : d]; } // cars go between two axes only to turn
template <Steps kStep> int32_t car_left(void*, uint8_t d) { return kStep[d]; }
template <Steps kStep> int32_t reverse_right(void*, uint8_t d) { return -kStep[(d + 1) % 8]; }
template <Steps kStep> int32_t reverse_left(void*, uint8_t d) { return -(kStep[(d + 7) % 8] + kStep[d % 2 ? (d + 7) % 8 : d]); }

constexpr port::Binding kMoves[] = {
    at<&new_move<moves::kRest>>(0x10001640, "MoveRest::construct"), at<&new_move<moves::kDiagonal>>(0x100018b0, "MoveDiagonal::construct"), at<&new_move<moves::kWalk>>(0x10001ae0, "MoveWalk::construct"),
    at<&new_move<moves::kRun>>(0x10001c80, "MoveRun::construct"), at<&new_move<moves::kTurnRight>>(0x10001dd0, "MoveTurnRight::construct"), at<&new_move<moves::kTurnLeft>>(0x10001ec0, "MoveTurnLeft::construct"),
    at<&new_move<moves::kEnter>>(0x100020a0, "MoveEnter::construct"), at<&new_move<moves::kBurgle>>(0x100022b0, "MoveBurgle::construct"), at<&new_move<moves::kLeave>>(0x10002430, "MoveLeave::construct"),
    at<&new_move<moves::kWeapon>>(0x10002630, "MoveWeapon::construct"), at<&new_move<moves::kKick>>(0x100028a0, "MoveKick::construct"), at<&new_move<moves::kFist>>(0x10002a90, "MoveFist::construct"),
    at<&new_move<moves::kPickUp>>(0x10002c50, "MovePickUp::construct"), at<&new_move<moves::kDrawGun>>(0x10002dd0, "MoveDrawGun::construct"), at<&new_move<moves::kThrow>>(0x10002f60, "MoveThrow::construct"),
    at<&new_move<moves::kMolotov>>(0x10003120, "MoveMolotov::construct"), at<&new_move<moves::kChant>>(0x100032c0, "MoveChant::construct"), at<&new_move<moves::kFlirt>>(0x10003430, "MoveFlirt::construct"),
    at<&new_move<moves::kRave>>(0x100035a0, "MoveRave::construct"), at<&construct_push>(0x10003700, "MovePush::construct"), at<&new_move<moves::kBaricade>>(0x100038a0, "MoveBaricade::construct"),
    at<&new_move<moves::kBomb>>(0x10003be0, "MoveBomb::construct"), at<&new_move<moves::kAmbient>>(0x10003d60, "MoveAmbient::construct"), at<&new_move<moves::kArrest>>(0x10003ee0, "MoveArrest::construct"),
    at<&new_move<moves::kCarTurnRight>>(0x10001020, "CarTurnRight::construct"), at<&new_move<moves::kCarTurnLeft>>(0x10001200, "CarTurnLeft::construct"),
    at<&new_move<moves::kCarReverseRight>>(0x10001320, "CarReverseRight::construct"), at<&new_move<moves::kCarReverseLeft>>(0x10001460, "CarReverseLeft::construct"),
    at<&make_unit_moves, Cdecl>(0x1000b460, "make_unit_moves"), at<&make_thing_moves, Cdecl>(0x10025dc0, "make_thing_moves"), at<&make_building_moves, Cdecl>(0x10004750, "make_building_moves"),
    at<&make_car_moves, Cdecl>(0x1001d8a0, "make_car_moves"), at<&set_name>(0x10001bf0, "Move::set_name"), at<&set_duration>(0x10001860, "Move::set_duration"),
    at<&set_all_durations>(0x10001880, "Move::set_all_durations"), at<&set_diagonal>(0x10001a00, "Move::set_diagonal"),
    at<&duration>(0x10001770, "Move::duration"), at<&diagonal_duration>(0x100019c0, "MoveDiagonal::duration"), at<&baricade_duration>(0x10003b40, "MoveBaricade::duration"),
    at<&stride<kStepX>>(0x100016c0, "Move::step_x"), at<&stride<kStepY>>(0x100016e0, "Move::step_y"), at<&push_step<kStepX>>(0x10003880, "MovePush::step_x"), at<&push_step<kStepY>>(0x10003890, "MovePush::step_y"),
    at<&car_right<kStepX>>(0x10001150, "CarTurnRight::step_x"), at<&car_right<kStepY>>(0x100011a0, "CarTurnRight::step_y"), at<&car_left<kStepX>>(0x100012e0, "CarTurnLeft::step_x"),
    at<&car_left<kStepY>>(0x10001300, "CarTurnLeft::step_y"), at<&reverse_right<kStepX>>(0x10001400, "CarReverseRight::step_x"), at<&reverse_right<kStepY>>(0x10001430, "CarReverseRight::step_y"),
    at<&reverse_left<kStepX>>(0x10001540, "CarReverseLeft::step_x"), at<&reverse_left<kStepY>>(0x100015b0, "CarReverseLeft::step_y"),
    at<&always_possible>(0x10001ad0, "Move::is_possible"), at<&moves::go>(0x10002000, "Move::go"), at<&moves::enter>(0x10002210, "MoveEnter::begin"), at<&moves::burgle>(0x100023b0, "MoveBurgle::begin"),
    at<&moves::leave>(0x10002590, "MoveLeave::begin"), at<&moves::attack_with_weapon>(0x10002780, "MoveWeapon::begin"),
    at<&moves::kick>(0x100029f0, "MoveKick::begin"), at<&moves::hit_with_fist>(0x10002be0, "MoveFist::begin"), at<&moves::pick_up_brick>(0x10002da0, "MovePickUp::begin"),
    at<&moves::draw_gun>(0x10002f00, "MoveDrawGun::begin"), at<&moves::throw_brick>(0x100030b0, "MoveThrow::begin"), at<&moves::throw_molotov>(0x10003250, "MoveMolotov::begin"), at<&moves::chant>(0x10003400, "MoveChant::begin"),
    at<&moves::flirt>(0x10003560, "MoveFlirt::begin"), at<&moves::rave>(0x100036c0, "MoveRave::begin"), at<&moves::push_object>(0x100039a0, "MoveBaricade::begin"), at<&moves::lay_bomb>(0x10003d00, "MoveBomb::begin"),
    at<&moves::be_ambient>(0x10003eb0, "MoveAmbient::begin"), at<&moves::arrest>(0x10004020, "MoveArrest::begin"),
};
constexpr port::Binding kThings[] = {
    at<&move_of<MoveTable::Things>>(0x10026340, "Thing::move_at"), at<&move_of<MoveTable::Buildings>>(0x10004a60, "Building::move_at"), at<&begin_action>(0x100263b0, "Thing::begin"), at<static_cast<void (*)(Thing*, int32_t)>(&make_info)>(0x100263f0, "Thing::make_info"),
    at<static_cast<void (*)(Thing*)>(&release)>(0x100264a0, "Thing::release"), at<static_cast<void (*)(Thing*)>(&after_loading)>(0x100264c0, "Thing::after_loading"),
    at<static_cast<bool (*)(Thing*)>(&step)>(0x10026580, "Thing::step"), at<static_cast<void (*)(Thing*)>(&die)>(0x10026680, "Thing::die"), at<&use_world, Cdecl>(0x10026700, "Thing::use_world"),
    at<static_cast<bool (*)(Thing*, float)>(&hurt)>(0x10026720, "Thing::hurt"),
    at<static_cast<void (*)(ContainerThing*)>(&release)>(0x10026880, "ContainerThing::release"), at<static_cast<void (*)(ContainerThing*)>(&after_loading)>(0x100268c0, "ContainerThing::after_loading"),
    at<&take_in>(0x10026990, "ContainerThing::take_in"), at<&let_out>(0x100269f0, "ContainerThing::let_out"), at<&set_most>(0x10026a50, "ContainerThing::set_most"),
    at<&exit_of>(0x10026a60, "ContainerThing::exit"), at<static_cast<void (*)(ContainerThing*, int32_t)>(&make_info)>(0x10026a80, "ContainerThing::make_info"),
    at<&has_room>(0x10026b00, "ContainerThing::has_room"), at<&occupant>(0x10026b10, "ContainerThing::occupant"), at<&occupant_number>(0x10026b30, "ContainerThing::occupant_number"),
    at<&occupants>(0x10026b60, "ContainerThing::occupants"), at<&kind_of>(0x1001dc90, "Car::kind"),
};
constexpr port::Binding kMap[] = {
    at<&cells>(0x100289d0, "Map::cells"), at<&number_at>(0x10028ec0, "Map::number_at"), at<&neighbour>(0x10028ee0, "Map::neighbour"), at<&neighbour_of_vehicle>(0x10028fd0, "Map::neighbour_of_vehicle"),
    at<&is_open>(0x100289e0, "Map::is_open"), at<static_cast<void (*)(const Map*, Thing*, int32_t, int32_t, Numbers*)>(&things_around)>(0x100290b0, "Map::things_around"), at<static_cast<void (*)(const Map*, int32_t, int32_t, int32_t, int32_t, Numbers*)>(&things_within)>(0x10029080, "Map::things_within"), at<&things_in_sector>(0x10028450, "Map::things_in_sector"),
    at<static_cast<Unit* (*)(const Map*, int32_t, int32_t)>(&nearest_unit)>(0x10029300, "Map::nearest_unit"), at<&add_thing>(0x100284a0, "Map::add_thing"), at<&remove_thing>(0x10028680, "Map::remove_thing"), at<&clear_place>(0x10028880, "Map::clear_place"),
    at<&move_on_map>(0x10028a30, "Map::move_thing"), at<&create_cells>(0x10028360, "Map::create"), at<&take_over_cells>(0x100282c0, "Map::take_over_cells"), at<&uses_knowledge>(0x100282a0, "Map::after_loading"),
    at<&place>(0x10029560, "ThingSector::place"), at<&move_in_sector>(0x100293d0, "ThingSector::move"),
};
// The program has the same class for its own map.
template <auto Fn> void both(std::vector<port::Binding>& v, addr program, addr logic, const char* name) {
    v.push_back(port::bind<Fn, Thiscall>("hooligans", program, name));
    v.push_back(port::bind<Fn, Thiscall>("logix", logic, name));
}
void add_cells(std::vector<port::Binding>& v) {
    v.push_back(method<&KnowledgeMap::cell>(0x10066320, "KnowledgeMap::cell"));
    v.push_back(method<&KnowledgeMap::set_cell>(0x10066640, "KnowledgeMap::set_cell"));
    v.push_back(method<&KnowledgeMap::set_thing>(0x10066360, "KnowledgeMap::set_thing"));
    v.push_back(method<&KnowledgeMap::set_sector>(0x100663d0, "KnowledgeMap::set_sector"));
    v.push_back(method<&KnowledgeMap::set_covered>(0x10066550, "KnowledgeMap::set_covered"));
    v.push_back(method<&KnowledgeMap::set_entrance>(0x100665d0, "KnowledgeMap::set_entrance"));
    v.push_back(method<&KnowledgeMap::create>(0x100660e0, "KnowledgeMap::create"));
    v.push_back(method<&KnowledgeMap::resize>(0x10066020, "KnowledgeMap::resize"));
    v.push_back(method<&KnowledgeMap::is_entrance>(0x100662d0, "KnowledgeMap::is_entrance"));
    v.push_back(method<&KnowledgeMap::is_covered>(0x10066230, "KnowledgeMap::is_covered"));
    both<&Method<&KnowledgeMap::thing>::call>(v, 0x478940, 0x10066150, "KnowledgeMap::thing");
    both<&Method<&KnowledgeMap::sector>::call>(v, 0x478990, 0x100661a0, "KnowledgeMap::sector");
    both<&Method<&KnowledgeMap::is_blocked>::call>(v, 0x4789d0, 0x100661e0, "KnowledgeMap::is_blocked");
    both<&cell_bit<KnowledgeMap::kBricks>>(v, 0x478a20, 0x10066280, "KnowledgeMap::has_bricks");
}
void add_characters(std::vector<port::Binding>& v) {
    add_character<UnitClass::Plain>(v, 0x1000d150, 0x1000d160, 0x1000d170, 0x1000d180, 0x1000d190);
    add_character<UnitClass::Supporter>(v, 0x10018f60, 0x10018f70, 0x10018f80, 0x10018f90, 0x10018fa0);
    add_character<UnitClass::Hooligan>(v, 0x10014920, 0x10014930, 0x10014940, 0x10014950, 0x10014960);
    add_character<UnitClass::Rat>(v, 0x10015cc0, 0x10015cd0, 0x10015ce0, 0x10015cf0, 0x10015d00);
    add_character<UnitClass::Raver>(v, 0x10015ec0, 0x10015ed0, 0x10015ee0, 0x10015ef0, 0x10015f00);
    add_character<UnitClass::Biker>(v, 0x10011bd0, 0x10011be0, 0x10011bf0, 0x10011c00, 0x10011c10);
    add_character<UnitClass::Bulch>(v, 0x10012a90, 0x10012aa0, 0x10012ab0, 0x10012ac0, 0x10012ad0);
    add_character<UnitClass::Chick>(v, 0x10013390, 0x100133a0, 0x100133b0, 0x100133c0, 0x100133d0);
    add_character<UnitClass::Suit>(v, 0x10017650, 0x10017660, 0x10017670, 0x10017680, 0x10017690);
    add_character<UnitClass::Leader>(v, 0x10015650, 0x10015660, 0x10015670, 0x10015680, 0x10015690);
    add_character<UnitClass::Police>(v, 0x1000aa20, 0x1000aa30, 0x1000aa40, 0x1000aa50, 0x1000aa60);
    add_character<UnitClass::RiotOfficer>(v, 0x10008550, 0x10008560, 0x10008570, 0x10008580, 0x10008590);
}
} // namespace

std::span<const port::Binding> unit_bindings() {
    static const std::vector<port::Binding> all = [] {
        std::vector<port::Binding> v(std::begin(kUnits), std::end(kUnits));
        v.insert(v.end(), std::begin(kMoves), std::end(kMoves));
        v.insert(v.end(), std::begin(kThings), std::end(kThings));
        v.insert(v.end(), std::begin(kMap), std::end(kMap));
        add_cells(v);
        add_characters(v);
        return v;
    }();
    return all;
}
} // namespace hgn::logic
