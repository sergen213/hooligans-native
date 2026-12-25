// What each kind of person does with every thing of a level: the functions of the virtual tables, called one by one.
#include "world.h"
#include "logic/player.h"
#include "logic/units.h"
#include "logic/vehicles.h"

namespace hgn::logic::test {
namespace {
constexpr const char* kPeople[] = {"UnitRat", "UnitRaver", "UnitSupporter", "UnitSuit", "UnitPolice", "UnitRiotsquad", "UnitBiker", "UnitSkin", "UnitBulch", "UnitLeader", "UnitChick", "UnitHooligan", "UnitNobody", "Innocent15-Something"};
float share() { return float(roll(0, 1000)) / 1000.f; }
uint32_t yes_or_no() { return uint32_t(roll(0, 1)); }

// Two of each kind for each player and a car or two, close together, so that there is always a reason to fight, sing or flee.
std::vector<Unit*> make_crowd(Place at) {
    for (int32_t player = 1; player < 4; ++player) if (!world()->player(player)) run("LogicPlayer", 0, player); // the original does not look whether an owner exists
    std::vector<Unit*> people;
    for (const char* const name : kPeople)
        for (int32_t owner = 0; owner < 4; ++owner) {
            Unit* const u = static_cast<Unit*>(thing_of(spawn(name, at.x + roll(-5, 5), at.y + roll(-5, 5), uint32_t(roll(0, 7)), owner)));
            if (u) people.push_back(u);
        }
    return people;
}
void change_mood(Unit* u) {
    UnitInfo& i = u->unit();
    for (float UnitInfo::*const value : {&UnitInfo::fear, &UnitInfo::carefulness, &UnitInfo::anger, &UnitInfo::loyalty, &UnitInfo::beer, &UnitInfo::flirt, &UnitInfo::stamina}) i.*value = share();
    i.dope = share() * 0.5f;
    i.consciousness = 0.5f + share() * 0.5f;
    u->frustration = roll(0, 2) ? 0.f : share();
    u->already_there = roll(0, 3) == 0;
    i.weapon = roll(0, 3);
    i.ammo = roll(0, 3);
    if (roll(0, 1)) i.status ^= status::kHasBrick;
    if (roll(0, 2) == 0) i.status ^= status::kGunDrawn;
}
template <class... A> void slot(Unit* u, uint32_t number, A... a) { port::virtual_call<int32_t>(u, number, a...); }

void do_everything(Unit* u, const Things& all) {
    const auto thing = [&] { return any(all.all)->info->number; };
    const auto unit = [&] { return any(all.units)->info->number; };
    const KnowledgeMap& cells = *world()->map->strategy;
    const auto x = [&] { return roll(0, 1) ? u->info->x + roll(-6, 6) : roll(1, cells.width - 2); };
    const auto y = [&] { return roll(0, 1) ? u->info->y + roll(-6, 6) : roll(1, cells.height - 2); };
    port::virtual_call<void>(&u->brain, 5);       // looks around
    slot(u, 59, share(), roll(0, 2));
    slot(u, 108, share(), x(), y());
    slot(u, 109, share(), x(), y(), yes_or_no(), roll(0, 3));
    for (const uint32_t step : {110u, 111u, 112u, 113u, 114u, 115u, 120u}) slot(u, step, share(), roll(0, 2) ? unit() : thing(), yes_or_no());
    slot(u, 115, 0.9666f, unit(), yes_or_no());
    slot(u, 116, share());
    slot(u, 117, share(), unit(), roll(0, 1) ? thing() : 0, yes_or_no());
    slot(u, 118, share(), thing());
    if (u->inside) slot(u, 118, share(), u->inside->info->number);
    slot(u, 119, share(), x(), y(), yes_or_no(), 0);
    slot(u, 121, share(), x(), y());
    for (const uint32_t number : {80u, 81u, 87u, 88u, 97u, 101u, 102u, 103u, 124u, 128u, 129u}) slot(u, number);
    slot(u, 89, roll(1, 5));
    slot(u, 90, share() * 0.2f);
    slot(u, 131);
    text_of(u);
    port::virtual_call<void>(u->info.get(), 34, memory<char>(1024));

    if (as<Supporter>(u)) {
        for (const uint32_t number : {149u, 150u, 151u, 152u, 153u}) slot(u, number);
        static_cast<Supporter*>(u)->last_thrower = roll(0, 1) ? unit() : 0;
        slot(u, 149);
        run("Supporter::nearest_enemy", u);
        run("Supporter::nearest_bricks", u);
        run("Supporter::take_brick", u);
    }
    if (as<HardCore>(u)) {
        slot(u, 161, share(), roll(0, 1) ? thing() : 0, yes_or_no());
        slot(u, 160, share(), all.leaders.empty() ? unit() : any(all.leaders)->info->number, yes_or_no());
        if (u->owner()) slot(u, 158, roll(1, 2)), slot(u, 159); // dope can kill him, and the original counts the dead without asking whether there is a player
        if (!all.leaders.empty() && !as<Leader>(u)) {
            run("Leader::adopt", any(all.leaders), u);
            slot(u, 96, roll(0, 1) ? any(all.leaders)->info->number : 0);
        }
    }
    if (Police* const p = as<Police>(u)) {
        slot(p, 149, share(), unit(), roll(0, 1) ? any(all.containers)->info->number : 0, yes_or_no());
        slot(p, 150, share(), unit(), yes_or_no());
        for (const uint32_t step : {151u, 152u, 153u}) slot(p, step, share(), unit(), yes_or_no());
        p->worst_unit = unit();
        slot(p, 154, share(), x(), y(), yes_or_no());
    }
    if (as<RiotOfficer>(u)) {
        const int32_t guard_x = u->info->x, guard_y = u->info->y; // he stands there already
        for (const uint32_t step : {164u, 165u, 166u, 167u}) slot(u, step, share(), x(), y(), yes_or_no()), slot(u, step, share(), guard_x, guard_y, yes_or_no());
    }
    if (as<Hooligan>(u)) {
        for (int i = 0; i < 3; ++i) run("Hooligan::throw_molotov_at", u, share(), unit(), yes_or_no()), run("Hooligan::throw_molotov_to", u, share(), x(), y(), yes_or_no());
        run("Hooligan::weapon", u);
    }
    if (as<Suit>(u)) {
        for (int i = 0; i < 2; ++i) run("Suit::lay_bomb", u, share(), u->info->x, u->info->y, yes_or_no()), run("Suit::lay_bomb", u, share(), x(), y(), yes_or_no());
        for (const char* const name : {"Suit::begin_bomb", "Suit::begin_safe", "Suit::employer"}) run(name, u), static_cast<Suit*>(u)->job = uint8_t(roll(0, 2));
    }
    if (as<Chick>(u)) {
        static_cast<Chick*>(u)->clothes = roll(0, 2);
        for (int i = 0; i < 4; ++i) run("Chick::flirt_with", u, share(), unit()), run("Chick::flirt_once", u, any(all.units)), run("Chick::charm", u);
    }
    if (as<Raver>(u)) run("Raver::join_rave", u, share(), unit()), run("Raver::rave", u, share());
    if (as<Rat>(u)) run("Rat::burgle", u, share(), any(all.buildings)->info->number, yes_or_no());
    if (as<Leader>(u)) {
        for (int i = 0; i < 3; ++i) run("Leader::shoot", u, share(), unit(), yes_or_no());
        u->info->action.value = uint32_t(move_number(u->info->action.get())); // as it comes from the file
        run("Leader::after_loading", u);
    }
    if (as<Bulch>(u)) run("Bulch::move_baricade", u, share(), thing(), roll(0, 7), yes_or_no(), yes_or_no());
}

class People : public InLevel {};
TEST_P(People, Steps) {
    play([] {
        load_level(GetParam());
        make_crowd(free_place());
        for (int round = 0; round < 3; ++round) {
            const Things all(world());
            for (Unit* const u : all.units) {
                if (!(u->info->status & status::kAlive) || (u->info->status & (status::kArrested | status::kOutOfPlay))) continue;
                add_missing_players();
                change_mood(u);
                do_everything(u, all);
            }
            compute(10);
        }
    });
}
// Notices reach a unit in its next step.
TEST_P(People, Notices) {
    play([] {
        load_level(GetParam());
        make_crowd(free_place());
        const Things all(world());
        for (int round = 0; round < 40; ++round) {
            for (int i = 0; i < 12; ++i) {
                Unit* const u = any(all.units);
                if (u->info->status & status::kAlive) run("Brain::noticed", &u->brain, any(all.units)->info->number, any(std::vector<int32_t>{1, 3, 4, 6, 9}), share());
            }
            compute(2);
        }
        for (Unit* const u : all.units) {
            port::virtual_call<void>(&u->brain, 2, uint32_t(roll(0, 9)));
            port::virtual_call<void>(&u->brain, 7);
            port::virtual_call<void>(&u->brain, 8);
        }
    });
}
template <class T> void drive(T* u, ContainerThing* car, const std::string& type) {
    run("EnterThing", 0, u->info.get(), car->info.get());
    if (u->container() != car) return;
    DriverPart* const d = &u->driver_part;
    if (!d->is_driving()) d->take(static_cast<Vehicle*>(car_of(car)));
    for (int i = 0; i < 25 && u->container() == car && d->is_driving(); ++i) { // he may get out or be hit
        change_mood(u);
        const int32_t x = u->info->x + roll(-9, 9), y = u->info->y + roll(-9, 9);
        run(type + "::rate_drives", u, memory<float>(64), x, y);
        if (car_of(car)->kind() == CarKind::Tram) continue; // it covers no cells, and the original crashes
        for (int32_t move = 15; move < 21; ++move) {
            run(type + "::look_ahead", u, move);
            run(type + "::sound_horn", u, move);
        }
        run(type + "::drive_towards", u, share(), x, y, yes_or_no(), roll(0, 3));
        run(type + "::walk_towards", u, share(), x, y, yes_or_no(), roll(0, 3));
        const Things all(world());
        for (const char* const plan : {"make_planGoto", "make_planAttack", "make_planEnter", "make_planHijack", "make_planGotoThing"}) {
            if (i % 5 != 0 || (std::string_view(plan) == "make_planHijack" && type != "Biker") || !u->inside) continue;
            Plan* const p = run_for<Plan>(plan, 0);
            const bool to_place = std::string_view(plan) == "make_planGoto";
            p->target = to_place ? x : any(all.units)->info->number;
            p->detail = to_place ? y : 0;
            p->motivation = 0.9f;
            u->set_plan(p);
            compute(3);
        }
        if (u->container() != car) break;
        if (type == "Biker") run("Biker::runs_over", u, any(all.units)->info->number);
        port::virtual_call<uint8_t>(&u->brain, 11, roll(0, 1) ? 0 : roll(15, 20));
        for (const uint32_t step : {110u, 111u, 112u, 113u, 115u, 120u}) slot(u, step, share(), any(all.units)->info->number, yes_or_no());
        slot(u, 116, share());
        slot(u, 118, share(), any(all.buildings)->info->number);
        slot(u, 121, share(), x, y);
        for (const uint32_t number : {3u}) port::virtual_call<int32_t>(d, number);
        for (const uint32_t number : {4u, 5u, 6u}) port::virtual_call<void>(d, number, number == 4 ? u->info->x : number == 5 ? u->info->y : u->info->z);
    }
    port::virtual_call<uint8_t>(&u->brain, 11, 10); // and gets out
}
TEST_P(People, Drivers) {
    play([] {
        load_level(GetParam());
        for (const char* const vehicle : {"Vehicle022-Manta", "Vehicle025-golf", "Vehicle023-Tram", "Vehicle020-mebus", "Vehicle021-spelersbus"})
            for (const bool biker : {true, false}) {
                const Place at = free_place();
                make_crowd(at);
                auto* const car = static_cast<ContainerThing*>(thing_of(spawn(vehicle, at.x, at.y, uint32_t(roll(0, 7)), 0)));
                Unit* const u = static_cast<Unit*>(thing_of(spawn(biker ? "UnitBiker" : "UnitRiotsquad", at.x + 2, at.y + 2, 0, biker ? 1 : 3)));
                if (biker) drive(static_cast<Biker*>(u), car, "Biker");
                else drive(static_cast<RiotOfficer*>(u), car, "RiotOfficer");
                compute(20);
            }
    });
}
INSTANTIATE_TEST_SUITE_P(Levels, People, testing::Values(1, 4, 8));
} // namespace
} // namespace hgn::logic::test
