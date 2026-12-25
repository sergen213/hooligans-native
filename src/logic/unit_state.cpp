// How a unit feels: health, consciousness, fear, beer and dope. All values are between 0 and 1 if not said otherwise.
#include "logic/info.h"
#include "logic/things.h"
#include "logic/world.h"

namespace hgn::logic {
namespace {
constexpr int32_t kStand = 0, kFall = 15, kLie = 18, kStagger = 20;
constexpr int32_t kLying = -1;                    // ThingInfo::z
enum Sign : int32_t { kAfraid = 5 };

bool is_awake(const Unit* u) { return u->info->status & status::kAwake && u->info->status & status::kAlive; }
void add_fear(Unit* u, float fear) {
    UnitInfo& i = u->unit();
    const double timidity = u->timidity();
    i.fear = float((1.0 - i.fear) * timidity * fear + i.fear);
}
bool is_over(const Unit* u) {
    const ThingInfo& i = *u->info;
    return i.step >= uint8_t(static_cast<Move*>(i.action.get())->duration(i.picture, i.direction & 7));
}
void count_suicide(Unit* u) {
    const int32_t owner = u->owner();
    Player* const p = things_world()->player(owner);
    if (!p) return;                               // the original crashes when the unit belongs to nobody
    p->add(Param::Deaths, 1);
    p->add(Param::Suicides, 1);
}
// Falls or stays on the ground. Asks for each move twice like the original, which has it from a table.
void fall_down(Unit* u) {
    u->begin(u->move_at(kFall));
    announce(u, u->move_at(kFall));
    cancel_plans(u);
}
void stay_down(Unit* u) {
    u->begin(u->move_at(kLie));
    u->set_z(kLying);
    announce(u, u->move_at(kLie));
}
// The same for those who faint; the original has this step on the heap.
struct HeapStep {
    HeapStep(Unit* u, int32_t move) { fill_step(*step, u, u->move_at(move)); }
    ~HeapStep() { guest::free(guest::to_guest(step)); }
    HeapStep(const HeapStep&) = delete;
    MoveStep* step = allocate<MoveStep>();
};
void faint(Unit* u) {
    const HeapStep s(u, kFall);
    u->begin(u->move_at(kFall));
    notify::action(things_world(), u->info->number, s.step);
    cancel_plans(u);
}
void lie_there(Unit* u) {
    const HeapStep s(u, kLie);
    u->begin(u->move_at(kLie));
    u->set_z(kLying);
    notify::action(things_world(), u->info->number, s.step);
}
} // namespace

// ---- character ------------------------------------------------------------------------------------------
constexpr Character kCharacters[] = {             // in the order of UnitClass
    {0, 2, 2, 2, 0.8f}, {1, 1.5f, 1.4f, 1.5f, 1}, {0.9f, 0.8f, 1.25f, 1, 1.25f}, {2, 1, 1.5f, 1.5f, 1.5f}, {1.75f, 1, 1.75f, 0.5f, 1.25f}, {1.5f, 0.75f, 0.75f, 0.75f, 0.6f},
    {0.85f, 1.5f, 0.5f, 1.5f, 0.5f}, {0.8f, 1.2f, 2, 0.5f, 0.6f}, {1.2f, 0.6f, 1.25f, 1, 0.6f}, {1, 1, 1, 1, 1}, {1.2f, 0.8f, 0.9f, 1.5f, 1.4f}, {0.85f, 1, 0.9f, 1.5f, 0.8f}
};
const Character& character(UnitClass c) { return kCharacters[size_t(c)]; }

// ---- weapons --------------------------------------------------------------------------------------------
Weapon* weapon_in_hand(const Unit* u) { return things_world()->weapons->hit[u->info->picture % kUnitKinds][u->unit().weapon].get(); }
Weapon* fist(const Unit* u) { return things_world()->weapons->hit[u->info->picture % kUnitKinds][0].get(); }
Weapon* kick(const Unit* u) { return things_world()->weapons->kick[u->info->picture % kUnitKinds].get(); }
double strength(const Unit* u) {
    const int32_t kind = u->info->picture >= kUnitKinds ? 0 : u->info->picture;
    const Weapon& w = *things_world()->weapons->hit[kind][u->unit().weapon];
    return double(w.consciousness_damage) + double(w.health_damage);
}
bool use_ammo(Unit* u) {
    int32_t& ammo = u->unit().ammo;
    if (ammo < 1) return false;
    --ammo;
    return true;
}
int32_t attitude(Unit* u, int32_t number) {
    if (number >= kNoThing) return 0;
    Thing* const t = things_world()->thing(number);
    if (!t) return 0;                             // the original crashes here
    const int32_t owner = t->owner();
    return owner == 0 ? 0 : owner == u->owner() ? 1 : -1;
}

// ---- each step ------------------------------------------------------------------------------------------
bool step(Unit* u) {
    UnitInfo& i = u->unit();
    if (!step(static_cast<Thing*>(u))) {          // dead
        const int32_t action = move_number(i.action.get());
        if (action == kFall) {
            if (is_over(u)) stay_down(u);
        } else if (action != kLie) fall_down(u);
        return false;
    }
    if (below(i.consciousness, 1)) {
        i.consciousness = float(i.consciousness - double(-0.001f));
        if (below(i.consciousness, 0)) i.consciousness = 0.0003f;
    }
    if (i.status & status::kAwake) {
        if (!(i.consciousness > 0.05f)) i.status &= ~status::kAwake;
        else if (think(&u->brain) == 0) think(&u->brain);
        return true;
    }
    const int32_t action = move_number(i.action.get());
    if (action == kFall) {
        if (is_over(u)) lie_there(u);
    } else if (action != kLie) faint(u);
    if (below(i.consciousness, 0.5f)) return true;
    i.status |= status::kAwake;
    u->begin(u->move_at(kStand));
    announce(u, u->move_at(kStand));
    u->set_z(0);
    return true;
}
bool hurt(Unit* u, float health) {
    const UnitInfo& i = u->unit();
    return hurt(static_cast<Thing*>(u), float((2.0 - i.dope) * (1.0 - i.armour) * health * 0.5));
}
void daze(Unit* u, float strength) {
    UnitInfo& i = u->unit();
    if (below(i.consciousness, 0) || i.status & status::kArrested) return;
    i.consciousness = float(i.consciousness - (1.0 - i.dope) * (1.0 - i.armour) * strength);
    if (!(i.status & status::kAwake) || !(strength > 0.02f)) return;
    const int32_t action = move_number(i.action.get());
    if (action >= 2 && action <= 4) return;       // walks on
    Move* const m = begin(u, kStagger);
    announce(u, m);
    u->brain.set_wait(uint8_t(m->duration(i.picture, 0)));
}
void drink(Unit* u, int32_t beer) {
    UnitInfo& i = u->unit();
    i.beer = float(beer * double(0.02f) * u->thirst() + i.beer);
    if (i.beer > 1) i.beer = 1;
}
void breathe_gas(Unit* u) {
    UnitInfo& i = u->unit();
    if (!(i.status & status::kArrested)) i.consciousness = float(i.consciousness - (1.0 - i.dope) * 0.02f);
}
void scare(Unit* u, float fear, int32_t sign) {
    if (!is_awake(u)) return;
    add_fear(u, fear);
    if (sign != 0) show_sign(things_world(), u, kAfraid, sign);
}
void calm(Unit* u) { u->unit().anger = float(double(u->unit().anger) * 0.8f); }
void sober_up(Unit* u) {
    UnitInfo& i = u->unit();
    i.fear = float(double(i.fear) * 0.95f);
    i.anger = float(double(i.anger) * 0.95f);
    i.beer = float(i.beer - double(0.001f));
    if (below(i.beer, 0)) i.beer = 0;
    i.fear = float(i.fear - double(i.beer) * 0.1f);
    if (below(i.fear, 0)) i.fear = 0;
    i.anger = float(i.anger - double(i.beer) * -0.08f);
    if (i.anger > 1) i.anger = 1;
    i.consciousness = float(i.consciousness - double(i.consciousness) * i.beer * 0.001f);
    const double endurance = u->endurance();
    i.stamina = float(i.stamina - (1.0 - i.stamina) * endurance * -0.01f);
    i.stamina = float(i.stamina - double(i.dope) * -0.2f);
    if (i.stamina > 1) i.stamina = 1;
    i.dope = i.dope > 0.001f ? float(i.dope - double(0.001f)) : 0.f;
    if (i.dope >= 1.15f) die_for_player(u);       // more than one dose too many
    else if (i.dope > 1) i.dope = 1;
}
void feel(Unit* u) {
    UnitInfo& own = u->unit();
    if (own.status & (status::kArrested | status::kOutOfPlay)) return;
    constexpr int32_t kPolice = 3;
    const float health = own.health;
    float enemies = 0, pressure = 0, friends = float(u->strength() * health);
    int32_t count = 0;
    int32_t number;
    for (int32_t i = 0; (number = u->brain.seen(i)) != 0; ++i) {
        if (number >= kNoThing) continue;
        Thing* const t = things_world()->thing(number);
        if (!t || !t->info->is_unit()) continue;  // without the thing the original crashes
        Unit* const other = static_cast<Unit*>(t);
        int32_t x, y;
        nearest_cell(t, own.x, own.y, &x, &y);
        float away = float(distance(own.x, own.y, x, y));
        if (away == 0) away = 0.1f;
        const float other_health = other->info->health;
        const float weight = float(other->strength() * other_health / away);
        if (u->owner() == 0) {
            if (other->owner() == 0 || other->owner() == kPolice) continue;
            pressure = float(pressure - weight * -4.0);
            enemies = float((1.0 - enemies) * weight + enemies);
            ++count;
        } else if (other->owner() == own.owner) friends = float((1.0 - friends) * weight + friends);
        else {
            const UnitInfo& his = other->unit();
            pressure = float(pressure - double(his.anger) * weight * -5.0);
            enemies = float((1.0 - enemies) * weight + enemies);
            ++count;
            if (!other->is_police()) continue;
            pressure = float(pressure - double(his.anger) * weight * -2.0);
            enemies = float(enemies - (1.0 - enemies) * weight * -4.0);
            ++count;
        }
    }
    own.carefulness = float(enemies - double(friends) * 0.5);
    if (below(own.carefulness, 0)) own.carefulness = 0;
    const double fear = count ? pressure / double(count) : pressure;
    if (fear > own.fear) own.fear = float(fear);
    if (own.fear > 1) own.fear = 1;
}

// ---- death and prison -----------------------------------------------------------------------------------
void die(Unit* u) {
    UnitInfo& i = u->unit();
    i.ammo = 0;
    i.anger = i.boredom = i.carefulness = i.consciousness = i.fear = i.flirt = i.loyalty = i.stamina = 0;
    die(static_cast<Thing*>(u));
}
void die_for_player(Unit* u) {
    u->die();
    count_suicide(u);
}
void become_prisoner(Unit* u) {
    constexpr int32_t kPolice = 3;
    constexpr auto kArrests = int32_t(11);        // value of a player: his men that were arrested, or whom the police arrested
    if (const int32_t owner = u->owner()) {
        if (Player* const p = things_world()->player(owner)) p->add(kArrests, 1);
        if (Player* const p = things_world()->player(kPolice)) p->add(kArrests, 1);
    }
    UnitInfo& i = u->unit();
    i.anger = i.fear = 0;
    i.weapon = i.ammo = 0;
    i.consciousness = i.carefulness = 1;
    i.status |= status::kArrested;
    cancel_plans(u);
}
void set_inside(Unit* u, ContainerThing* c) {
    UnitInfo& i = u->unit();
    u->inside = {guest::to_guest(c)};
    if (!c) {
        i.status &= ~status::kInside;
        i.situation = Situation::LeftFoot;
        return;
    }
    i.status |= status::kInside;
    if (c->is_amusing()) i.situation = Situation::InAmusement;
    else if (c->is_building() || c->is_store()) i.situation = Situation::InBuilding;
    else if (c->is_vehicle()) i.situation = Situation::InVehicle;
}

// ---- beginning and end ----------------------------------------------------------------------------------
void make_info(Unit* u, int32_t move) {
    u->info = {guest::to_guest(make_unit_info())};
    begin(u, move);
}
void release(Unit* u) {
    base::destroy_object(u->move.get());
    release(static_cast<Thing*>(u));
}
void after_loading_mission(Unit* u) {
    UnitInfo& i = u->unit();
    u->goal_x = u->goal_y = 0;
    u->frustration = 0;
    i.loyalty = 1.1f;                             // more than any order needs
    switch (UnitKind(i.picture)) {
    case UnitKind::Rat: i.armour = 0; break;
    case UnitKind::Raver: i.armour = 0.05f; break;
    case UnitKind::Police: i.armour = 0.3f; break;
    case UnitKind::RiotSquad: i.armour = 0.35f; break;
    case UnitKind::Biker: i.armour = 0.15f; break;
    case UnitKind::Bulch: i.armour = 0.25f; break;
    case UnitKind::Leader: i.armour = 0.2f; break;
    case UnitKind::Hooligan: i.armour = 0.1f; break;
    default: break;
    }
}
} // namespace hgn::logic
