#include "logic/moves.h"
#include "base/objects.h"
#include "logic/combat.h"
#include "logic/things.h"
#include <algorithm>

namespace hgn::logic {
// ---- the kinds ------------------------------------------------------------------------------------------
struct MoveKind {
    Table table;
    int32_t number, cells, turn;
    float effort;
    const char* names[2];                         // the second one replaces the first; 0 = none
    uint8_t durations[kUnitKinds], diagonal[kUnitKinds]; // for each UnitKind
    uint32_t diagonal_known = 0;                  // bits. Fault of the original: the others are never set. 0: the kind has none at all
};
namespace {
constexpr uint32_t kAll = (1u << kUnitKinds) - 1;
} // namespace
#define SAME(n) {n, n, n, n, n, n, n, n, n, n, n, n, n}
namespace moves {
const MoveKind
    kRest{Table::MoveRest, 0, 0, 0, -0.01f, {}, SAME(1), {}},
    kDiagonal{Table::MoveDiagonal, 0, 0, 0, -0.01f, {}, SAME(1), {1}, 1},
    kWalk{Table::MoveWalk, 2, 1, 0, -0.005f, {"MoveWalk"}, {8, 8, 8, 8, 9, 10, 8, 8, 8, 8, 8, 10, 8}, {8, 9, 10, 8, 10, 11, 9, 9, 8, 10, 9, 12, 9}, kAll},
    kRun{Table::MoveRun, 2, 1, 0, 0.01f, {"MoveWalk"}, {5, 3, 4, 5, 8, 6, 5, 6, 5, 6, 5, 7, 5}, {6, 3, 4, 5, 8, 6, 5, 6, 6, 6, 5, 7, 5}, kAll},
    kTurnRight{Table::MoveTurnRight, 5, 0, 1, 0, {"MoveCW"}, {}, {}}, kTurnLeft{Table::MoveTurnLeft, 6, 0, -1, 0, {"MoveCCW"}, {}, {}},
    kEnter{Table::MoveEnter, 9, 1, 0, -0.005f, {"MoveEnter"}, SAME(6), SAME(6), kAll}, kLeave{Table::MoveLeave, 10, 1, 0, -0.005f, {"MoveExit"}, SAME(10), SAME(10), kAll},
    kBurgle{Table::MoveBurgle, 22, 0, 0, -0.005f, {"MoveBurgle"}, {1, 80, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1}, {1, 80}, 3},
    kWeapon{Table::MoveWeapon, 11, 0, 0, 0.1f, {"MoveWeapon"}, {13, 12, 8, 1, 8, 5, 8, 8, 1, 8, 15, 8, 1}, {}},
    kFist{Table::MoveFist, 12, 0, 0, 0.1f, {"MoveFist"}, {1, 6, 7, 7, 9, 8, 9, 8, 9, 7, 6, 1, 10}, {}},
    kKick{Table::MoveKick, 13, 0, 0, 0.07f, {"MoveKick"}, {1, 5, 6, 8, 8, 8, 7, 9, 7, 8, 6, 1, 8}, {}},
    kPickUp{Table::MovePickUp, 19, 0, 0, 0.02f, {"MovePickUp"}, {1, 7, 8, 3, 1, 1, 1, 9, 1, 8, 7, 1, 9}, {}},
    kDrawGun{Table::MoveDrawGun, 29, 0, 0, -0.01f, {"MoveDrawGun"}, {1, 1, 1, 1, 1, 20, 20, 1, 1, 1, 12, 1, 1}, {}},
    kThrow{Table::MoveThrow, 14, 0, 0, 0.02f, {"MoveThrow"}, {1, 8, 7, 10, 10, 1, 1, 10, 10, 8, 9, 1, 10}, {}},
    kMolotov{Table::MoveMolotov, 14, 0, 0, 0.1f, {"MoveMolotov"}, {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 10}, {}},
    kChant{Table::MoveChant, 16, 0, 0, 0, {"MoveChant"}, {1, 10, 7, 11, 1, 1, 1, 11, 8, 12, 9, 1, 9}, {}},
    kFlirt{Table::MoveFlirt, 21, 0, 0, 0.24f, {"MoveFlirt"}, {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 46, 1}, {}},
    kRave{Table::MoveRave, 24, 0, 0, 0, {"MoveRave"}, {1, 1, 31, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1}, {}},
    kBaricade{Table::MoveBaricade, 23, 1, 0, 0.12f, {"MoveBaricade"}, {1, 1, 1, 1, 1, 1, 1, 1, 1, 24, 1, 1, 1}, {1, 0, 0, 0, 0, 0, 0, 0, 0, 24}, 1 | 1 << 9},
    kBomb{Table::MoveBomb, 25, 0, 0, 0, {"MoveBomb"}, {1, 1, 1, 1, 34, 1, 1, 1, 1, 1, 1, 1, 1}, {}},
    kAmbient{Table::MoveAmbient, 1, 0, 0, 0, {"Ambient"}, {19, 85, 54, 0, 77, 46, 35, 99, 1, 90, 99, 52, 78}, {}},
    kArrest{Table::MoveArrest, 30, 0, 0, 0.1f, {"Arrest"}, {0, 0, 0, 0, 0, 20, 0, 0, 0, 0, 0, 0, 0}, {}},
    kCarTurnRight{Table::CarTurnRight, 16, 0, 1, 0, {"MoveCW", "drive CW"}, SAME(4), {}}, kCarTurnLeft{Table::CarTurnLeft, 17, 0, -1, 0, {"MoveCW", "drive CCW"}, SAME(4), {}},
    kCarReverseRight{Table::CarReverseRight, 19, 0, 1, 0, {"MoveCW", "reverse CW"}, SAME(4), {}},
    kCarReverseLeft{Table::CarReverseLeft, 20, 0, -1, 0, {"MoveCW", "reverse CCW"}, SAME(4), {}};
} // namespace moves
#undef SAME

namespace {
void rename(Move* m, const char* name) {
    m->name.clear();
    m->name.append(name);
}
} // namespace
Move* construct(Move* m, const MoveKind& k) {
    base::construct_xiii_object(base::kLogic, m);
    m->name.construct();
    m->name.assign("MoveRest");
    for (const char* name : k.names)
        if (name) rename(m, name);
    m->table = table(k.table);
    m->number = k.number;
    m->cells = int8_t(k.cells);
    m->turn = int8_t(k.turn);
    m->effort = k.effort;
    std::ranges::copy(k.durations, m->durations);
    for (int32_t i = 0; i < kUnitKinds; ++i)
        if (k.diagonal_known >> i & 1) static_cast<DiagonalMove*>(m)->diagonal[i] = k.diagonal[i];
    return m;
}
Push* construct_push(Push* m, int32_t direction) {
    constexpr int32_t kPushedObject = 0, kBulch = int32_t(UnitKind::Bulch);
    construct(m, moves::kRest);
    m->table = table(Table::MovePush);
    std::memcpy(&m->direction, &direction, sizeof direction);
    m->effort = 0.12f;
    m->durations[kBulch] = 24;
    m->durations[kPushedObject] = 4;
    m->cells = 1;
    m->number = direction + 2;
    char name[] = "ObjectMove0";
    name[sizeof name - 2] = char('0' + direction);
    rename(m, name);
    return m;
}

namespace {
Move* make(const MoveKind& k) { return construct(k.diagonal_known ? allocate<DiagonalMove>() : allocate<Move>(), k); }
Move* make(const MoveKind& k, int32_t number, const char* name) {
    Move* const m = make(k);
    m->number = number;
    rename(m, name);
    return m;
}
} // namespace
namespace {
// An empty table with places for `count` moves; the old ones are destroyed.
Objects<GameObject>& new_table(Ptr<Objects<GameObject>>& table, int32_t count) {
    if (!table) table = {guest::to_guest(base::construct_objects(base::kLogic, allocate<base::XIIIObjects>(), true))};
    else table->items.reserve(0, 4);
    table->items.reserve(count, 4);
    return *table;
}
Move* rest(int32_t number, const char* name, int32_t duration = 1) {
    Move* const m = make(moves::kRest, number, name);
    std::ranges::fill(m->durations, uint8_t(duration));
    return m;
}
} // namespace
void make_thing_moves() {
    Objects<GameObject>& all = new_table(move_table(MoveTable::Things), 15);
    int32_t next = 0;
    const auto add = [&](Move* m) { all.begin()[next++] = {guest::to_guest(m)}; };
    add(rest(0, "ObjectRest"));
    add(rest(1, "ObjectTrashed"));
    for (int32_t direction = 0; direction < 8; ++direction) add(construct_push(allocate<Push>(), direction));
    add(rest(10, "ObjectFallForward", 10));
    add(rest(11, "ObjectDownForward"));
    add(rest(12, "ObjectFallBack", 10));
    add(rest(13, "ObjectDownBack"));
    add(rest(14, "ObjectAmbient", 50));
}
void make_building_moves() {
    static constexpr const char* kNames[] = {"BuildingStateNormal", "BuildingStateBroken", "BuildingStateTrashed", "BuildingStateRepair", "BuildingAnimBroken", "BuildingAnimTrashed", "BuildingAnimBeginRepair", "BuildingAnimEndRepair"};
    Objects<GameObject>& all = new_table(move_table(MoveTable::Buildings), std::size(kNames));
    for (int32_t i = 0; i < int32_t(std::size(kNames)); ++i) all.begin()[i] = {guest::to_guest(rest(i, kNames[i]))};
}
void make_car_moves() {                           // places 0 to 14 stay empty
    constexpr int32_t kDrive = 15, kReverse = 18;
    constexpr int32_t kGolfCart = 1, kSlowVehicle = 2, kTeamBus = 3; // see place_of_car
    Objects<GameObject>& all = new_table(move_table(MoveTable::Cars), 21);
    const auto add = [&](int32_t place, Move* m) {
        m->durations[kGolfCart] = 3;
        all.begin()[place] = {guest::to_guest(m)};
    };
    const auto straight = [&](int32_t number, const char* name, int32_t cells) {
        Move* const m = make(moves::kTurnRight, number, name);
        m->cells = int8_t(cells);
        m->turn = 0;
        std::ranges::fill(m->durations, 4);
        return m;
    };
    Move* const drive = straight(kDrive, "drive", 1);
    drive->durations[kSlowVehicle] = 2;
    drive->durations[kTeamBus] = 8;
    add(kDrive, drive);
    add(16, make(moves::kCarTurnRight));
    add(17, make(moves::kCarTurnLeft));
    add(kReverse, straight(kReverse, "reverse", -1));
    add(19, make(moves::kCarReverseRight));
    add(20, make(moves::kCarReverseLeft));
}
void make_unit_moves() {
    Objects<GameObject>& all = new_table(move_table(MoveTable::Units), 32);
    int32_t next = 0;
    const auto add = [&](Move* m) { all.begin()[next++] = {guest::to_guest(m)}; };
    add(make(moves::kRest));
    add(make(moves::kAmbient));
    add(make(moves::kWalk));
    add(make(moves::kRun, 3, "MoveRunLeft"));
    add(make(moves::kRun, 4, "MoveRunRight"));
    for (int32_t i = 0; i < 2; ++i) {             // places 7 and 8: while walking off the map
        add(make(moves::kTurnRight));
        add(make(moves::kTurnLeft));
    }
    add(make(moves::kEnter));
    add(make(moves::kLeave));
    add(make(moves::kWeapon));
    add(make(moves::kFist));
    add(make(moves::kKick));
    add(make(moves::kThrow));
    static constexpr uint8_t kFall[] = {8, 5, 7, 8, 5, 7, 7, 8, 1, 8, 11, 6, 9}, kDope[] = {13, 14, 13, 13, 13, 13, 13, 13, 13, 19, 13, 26, 13}, kHurt[] = {4, 4, 4, 6, 3, 6, 5, 5, 1, 4, 3, 4, 5};
    const auto add_rest = [&](int32_t number, const char* name, const uint8_t (&durations)[kUnitKinds]) {
        Move* const m = make(moves::kRest, number, name);
        std::ranges::copy(durations, m->durations);
        add(m);
    };
    add_rest(15, "MoveFall", kFall);
    add(make(moves::kChant));
    add_rest(17, "MoveDope", kDope);
    add(make(moves::kRest, 18, "MoveOut"));
    add(make(moves::kPickUp));
    add_rest(20, "MoveHurt", kHurt);
    add(make(moves::kFlirt));
    add(make(moves::kBurgle));
    add(make(moves::kBaricade));
    add(make(moves::kRave));
    add(make(moves::kBomb));
    add(make(moves::kRest, 26, "MoveBerserk"));
    add(make(moves::kMolotov));
    add(make(moves::kEnter, 28, "MoveHijack"));
    add(make(moves::kDrawGun));
    add(make(moves::kArrest));
    auto* const to_rave = static_cast<DiagonalMove*>(make(moves::kDiagonal, 2, "MoveJoinRave"));
    constexpr int32_t kRaver = int32_t(UnitKind::Raver); // counts as walking for everybody who asks for the number
    to_rave->durations[kRaver] = 8;
    to_rave->diagonal[kRaver] = 10;
    to_rave->effort = -0.005f;
    add(to_rave);
}

// ---- how long and how far -------------------------------------------------------------------------------
namespace {
// Cars use the durations of the first kinds of people.
int32_t place_of_car(const Move* m, int32_t picture) {
    constexpr int32_t kFirstOfCars = 15;
    if (m->number < kFirstOfCars) return 0;
    const char* const name = picture_name(world(), picture);
    if (begins_with(name, "vehicle025")) return 1;
    if (begins_with(name, "vehicle03") && name[9] != '8') return 2;
    return begins_with(name, "vehicle021") ? 3 : 0;
}
} // namespace
uint8_t duration(const Move* m, int32_t picture, uint8_t) { return m->durations[picture < kUnitKinds ? picture : place_of_car(m, picture)]; }
uint8_t diagonal_duration(const DiagonalMove* m, int32_t picture, uint8_t direction) {
    const int32_t kind = picture < kUnitKinds ? picture : 0;
    return direction % 2 ? m->diagonal[kind] : duration(m, kind, direction);
}
uint8_t baricade_duration(const DiagonalMove* m, int32_t picture, uint8_t direction) {
    return diagonal_duration(m, begins_with(picture_name(world(), picture), "move") ? int32_t(UnitKind::Bulch) : picture, direction);
}

// ---- what happens ---------------------------------------------------------------------------------------
namespace {
struct Cell { int32_t x, y; };
Cell goal_of(Unit* u) {
    const port::Temporary<Cell> c;
    port::virtual_call<void>(u, 104, &c->x, &c->y);
    return *c;
}
Cell cell_ahead(Move* m, const Thing* t) {
    const int32_t direction = t->info->direction & 7;
    return {m->step_x(direction) + t->info->x, m->step_y(direction) + t->info->y};
}
bool attack(Logic* l, Unit* u, Weapon* w) {
    const Cell c = goal_of(u);
    return use_weapon(l, u, w, c.x, c.y);
}
Weapon* own_weapon(Unit* u, uint32_t slot) { return port::virtual_call<Weapon*>(u, slot); }
constexpr uint32_t kInHand = 101, kFists = 102, kFeet = 103;
bool move_ahead(Move* m, Thing* mover, const Thing* t, Logic* l) {
    const Cell c = cell_ahead(m, t);
    return can_move(l, mover, c.x, c.y, uint8_t(m->turn + (t->info->direction & 7) + 8) % 8);
}
Weapon* unused_tool(Suit* s, uint8_t job, const Ptr<Weapon>& tool) { // a suit does only one job
    if (s->job != 0) return nullptr;
    s->job = job;
    return tool.get();
}
Weapon* thrown_by(const Hooligan* h) {            // their grades continue those of weapons in the hand
    const UnitInfo& i = h->unit();
    const WeaponTable& w = *things_world()->weapons;
    return i.ammo > 0 ? (&w.bomb)[i.weapon - WeaponTable::kGrades].get() : nullptr;
}
} // namespace

namespace moves {
bool go(Move* m, Thing* t, Logic* l) { return move_ahead(m, t, t, l); }
bool enter(Move* m, Thing* t, Logic* l) {
    Unit* const u = as<Unit>(t);
    if (!u) return false;
    const Cell c = cell_ahead(m, t);
    return enter_door(l, u, c.x, c.y);
}
bool leave(Move* m, Thing* t, Logic* l) {
    Unit* const u = as<Unit>(t);
    if (!u) return false;
    const Cell c = cell_ahead(m, t);
    return leave_container(l, u, c.x, c.y);
}
bool burgle(Move*, Thing* t, Logic* l) {
    Rat* const rat = as<Rat>(t);
    if (!rat) return false;
    const int32_t direction = t->info->direction & 7;
    return burgle_door(l, rat, t->info->x + kStepX[direction], t->info->y + kStepY[direction]);
}
bool attack_with_weapon(Move*, Thing* t, Logic* l) {
    Unit* const u = as<Unit>(t);
    if (!u) return false;
    if (Suit* const s = as<Suit>(u); s && as<Bank>(u->container())) {
        const Cell c = goal_of(u);
        Weapon* const w = unused_tool(s, 2, things_world()->weapons->safecracker);
        return w && use_weapon(l, u, w, c.x, c.y);
    }
    const Cell c = goal_of(u);
    if (as<Leader>(u) || as<Police>(u)) u->info->status &= ~status::kGunDrawn;
    return use_weapon(l, u, own_weapon(u, kInHand), c.x, c.y);
}
bool kick(Move*, Thing* t, Logic* l) {
    Unit* const u = as<Unit>(t);
    if (!u) return false;
    if (Building* const b = as<Building>(u->container())) return kick_door(l, u, b);
    return attack(l, u, own_weapon(u, kFeet));
}
bool hit_with_fist(Move*, Thing* t, Logic* l) {
    Unit* const u = as<Unit>(t);
    return u && attack(l, u, own_weapon(u, kFists));
}
bool pick_up_brick(Move*, Thing* t, Logic*) {
    Supporter* const s = as<Supporter>(t);
    if (s) s->info->status |= status::kHasBrick;
    return s;
}
bool throw_brick(Move*, Thing* t, Logic* l) {
    Unit* const u = as<Unit>(t);
    if (!u) return false;
    u->info->status &= ~status::kHasBrick;
    return attack(l, u, l->weapons->brick.get());
}
bool throw_molotov(Move*, Thing* t, Logic* l) {
    Hooligan* const h = as<Hooligan>(t);
    Weapon* const w = h ? thrown_by(h) : nullptr;
    return w && attack(l, h, w);
}
bool draw_gun(Move*, Thing* t, Logic*) {
    Unit* u = as<Leader>(t);
    if (!u) u = as<Police>(t);
    if (u) u->info->status |= status::kGunDrawn;
    return u;
}
bool chant(Move*, Thing* t, Logic* l) {
    if (Leader* const leader = as<Leader>(t)) hear_chant(l, leader);
    return true;
}
bool flirt(Move*, Thing* t, Logic* l) {
    Chick* const c = as<Chick>(t);
    return c && hear_flirt(l, c);
}
bool rave(Move*, Thing* t, Logic* l) {
    constexpr uint32_t kRave = 9;
    if (!as<Raver>(t)) return false;
    alert_around(l, t->info->number, kRave, 0);
    return true;
}
bool push_object(DiagonalMove* m, Thing* t, Logic* l) {
    Bulch* const bulch = as<Bulch>(t);
    if (!bulch) return false;
    constexpr int32_t kBulch = int32_t(UnitKind::Bulch);
    const Cell c = goal_of(bulch);
    Thing* target = thing_at(l, c.x, c.y);
    if (!target) target = thing_with_origin(l, c.x, c.y);
    if (Baricade* const b = as<Baricade>(target)) {
        static constexpr port::Original<void(Baricade*, Unit*)> open_or_close{"logix", 0x10026dd0};
        open_or_close(b, bulch);
        m->cells = 0;
        m->durations[kBulch] = m->diagonal[kBulch] = 10;
        return true;
    }
    Pushable* const object = as<Pushable>(target);
    if (!object || !port::virtual_call<bool>(object, 3, bulch)) return false;
    m->cells = 1;                                 // he goes with it
    m->durations[kBulch] = m->diagonal[kBulch] = 24;
    move_ahead(m, bulch, t, l);
    return true;
}
bool lay_bomb(Move*, Thing* t, Logic* l) {
    Suit* const s = as<Suit>(t);
    Weapon* const w = s ? unused_tool(s, 1, things_world()->weapons->bomb) : nullptr;
    return w && use_weapon(l, s, w, t->info->x, t->info->y);
}
bool be_ambient(Move*, Thing* t, Logic*) {
    if (Unit* const u = as<Unit>(t)) port::virtual_call<void>(u, 127);
    return true;
}
bool arrest(Move*, Thing* t, Logic*) { return as<Police>(t); }
} // namespace moves
} // namespace hgn::logic
