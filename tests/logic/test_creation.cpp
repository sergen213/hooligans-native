// New things of every kind, and the life of buildings, vehicles and objects that the levels do not have or do not use.
#include "world.h"
#include "logic/buildings.h"
#include "logic/player.h"
#include "logic/units.h"
#include "logic/vehicles.h"

namespace hgn::logic::test {
namespace {
constexpr const char* kNames[] = {"UnitRat", "UnitRaver", "UnitSupporter", "UnitSuit", "UnitPolice", "UnitRiotsquad", "UnitBiker", "UnitSkin", "UnitBulch", "UnitLeader", "UnitChick", "UnitHooligan", "UnitNobody",
    "Innocent15-Something", "Innocent16-Client", "InnocentDriver", "Owner01", "Public01", "Shop01", "Home01", "Pub01", "Weapon01", "Dope01", "Girls01", "PDept", "PDept01", "Hotel01", "Bank01", "Shack01", "TransTrain",
    "Vehicle020-mebus", "Vehicle021-spelersbus", "Vehicle022-Manta", "Vehicle023-Tram", "Vehicle025-golf", "Vehicle026-truck", "Vehicle036-2CV", "Vehicle038-bus2", "Cup", "Push773", "Pushbox", "Movebox", "Obst763_flowerfield",
    "Obst776-flowerfield", "Obst777-flowerfield", "Obst773", "Obst100", "Scene12", "Brick4"};
Logic* l() { return world(); }
ThingInfo* spawn(const char* name, int32_t x, int32_t y, uint32_t direction, int32_t owner) { return run_for<ThingInfo>("CreateThing", 0, guest_text(name), x, y, 0, direction, owner); }
struct Place { int32_t x, y; };
Place free_place() {
    const KnowledgeMap& cells = *l()->map->strategy;
    for (;;) {
        const Place p{roll(8, cells.width - 9), roll(8, cells.height - 9)};
        bool open = true;
        for (int32_t dx = -3; dx <= 3; ++dx) for (int32_t dy = -3; dy <= 3; ++dy) open &= !cells.is_blocked(p.x + dx, p.y + dy) && !cells.thing(p.x + dx, p.y + dy);
        if (open || roll(0, 400) == 0) return p;
    }
}
// The conductor of a train has taken its place in the list of things.
Thing* thing_of(const ThingInfo* i) {
    Thing* const t = i ? l()->thing(i->number) : nullptr;
    if (!t || t->info.get() == i) return t;
    return &static_cast<Car*>(reinterpret_cast<TrainConductor*>(reinterpret_cast<uint8_t*>(t) - offsetof(TrainConductor, unit))->vehicle.get())->thing;
}
std::string text_of(Thing* t) {
    char* const out = memory<char>(512);
    port::virtual_call<void>(t, 82, out);
    return out;
}

TEST_F(LogicTest, Constructors) {
    play([] {
        load_level(1);
        for (const std::string& name : names_with("create_")) if (g_functions.find(name)->second.slots == 0) run(name, 0);
        for (const std::string& name : names_with("::construct_thing")) run(name, memory<char>(512));
        run("ShackInfo::construct", memory<char>(256));
        run("Cup::construct", memory<char>(64), 5, 6);
        run("Lane::construct", memory<char>(128), 1, 2, 3, 4, 5, 6);
        for (const char* const name : kNames) run("CreateThingInfo", 0, 3, 4, 1, 5, 2, guest_text(name));
        run("CreateThingInfo", 0, 3, 4, 1, 5, 2, guest_text("SuitHangout"));
        run("CreateThingInfo", 0, 3, 4, 1, 5, 2, nullptr);
    });
}
class Creation : public InLevel {};
TEST_P(Creation, Things) {
    play([] {
        load_level(GetParam());
        for (const char* const name : kNames)
            for (int i = 0; i < 2; ++i) {
                if (std::string_view(name) == "PDept") continue; // the original cannot save it: nobody registered the class. No level has one
                const auto [x, y] = free_place();
                Thing* const t = thing_of(spawn(name, x, y, uint32_t(roll(0, 7)), roll(0, 1) ? roll(1, 3) : 0));
                EXPECT_TRUE(t) << name;
                run("RenameThing", 0, t->info.get(), guest_text("Unit" + std::to_string(i)));
                run("RenameThing", 0, t->info.get(), guest_text(name));
                text_of(t);
                compute(3);
            }
        compute(150);
        // Everything is saved and loaded again. The original cannot load a shop owner who was saved in the street.
        for (Thing* const t : Things::of(l(), Class::ShopOwner)) if (!t->container()) run("DestroyThing", 0, t->info.get());
        MemoryStream s({}, 1 << 23);
        EXPECT_TRUE(uint8_t(run("LogicSave", 0, s.stream)));
        s.stream->seek(0);
        EXPECT_TRUE(uint8_t(run("LogicLoad", 0, s.stream)));
        compute(100);
        run("LogicStop", 0);
        run("LogicStop", 0);
        run("LogicStart", 0);
        run("LogicStart", 0);
    });
}
TEST_P(Creation, Buildings) {
    play([] {
        load_level(GetParam());
        for (const char* const name : {"Public01", "Shop01", "Home01", "Pub01", "Weapon01", "Dope01", "Girls01", "Hotel01", "Bank01", "Shack01", "PDept"}) {
            const auto [x, y] = free_place();
            ContainerThing* const b = static_cast<ContainerThing*>(thing_of(spawn(name, x, y, uint32_t(roll(0, 7)), 0)));
            SCOPED_TRACE(name);
            for (const float health : {0.39f, -0.1f, 0.96f, 0.02f, 0.04f, 0.99999f, 1.f}) {
                b->info->health = health;
                port::virtual_call<bool>(b, 57);
                port::virtual_call<bool>(b, 58, 0.05f);
            }
            std::vector<Unit*> guests;
            for (int32_t kind = 1; kind < 13; ++kind)
                for (int32_t owner = 1; owner <= 2; ++owner) guests.push_back(guest::ptr<Unit>(run("spawn_unit_inside", l(), kind, owner, b)));
            guests.push_back(guest::ptr<Unit>(run("spawn_leader_inside", l(), guest_text("Boss"), 1, b)));
            for (Unit* const u : guests) {
                port::virtual_call<bool>(b, 89, u);
                port::virtual_call<bool>(b, 90, u);
                port::virtual_call<bool>(b, 91, u);
            }
            Player* const p = l()->player(1);
            p->pay(1000000);
            const std::string kind = name;
            for (Unit* const u : guests) {
                const bool leader = as<Leader>(u);
                if (kind == "Dope01") leader ? run("DopeHouse::sell(leader)", b, u, 2, p) : run("DopeHouse::sell", b, u, p);
                if (kind == "Girls01") run("SexShop::sell_pleasure", b, u, p);
                if (kind == "Shack01") {
                    leader ? run("Warehouse::hand_out_dope(leader)", b, u, 3, p) : run("Warehouse::hand_out_dope", b, u, p);
                    for (int i = 0; i < 3; ++i) run("Warehouse::hand_out_ammo", b, u, p), run("Warehouse::hand_out_weapon", b, u, p);
                }
                if (kind == "Weapon01") for (int i = 0; i < 3; ++i) run("WeaponShop::sell", b, u, p), run("Unit::use_ammo", u), run("WeaponShop::sell_ammo", b, u, p);
            }
            if (kind == "Pub01") {
                b->info->owner = 1;
                for (int32_t hired = 0; hired < 13; ++hired) run("Pub::add_waiting", b, hired), run("Pub::waiting", b, hired), run("Pub::hire", b, hired, p);
                for (const int32_t glasses : {1, 40, 700}) run("Pub::give_beer", b, glasses, p);
                p->set(Param::Money, 3);
                run("Pub::give_beer", b, 7, p);
                p->set(Param::Money, 1000000);
            }
            if (kind == "Girls01") for (const int32_t clothes : {0, 1, 2, 2, 2, 2}) b->inside().most = 99, run("SexShop::sell_whore", b, p, clothes);
            if (kind == "Hotel01") for (int i = 0; i < 2; ++i) run("SuitHangout::hire", b, p);
            if (kind == "Hotel01") {
                for (Unit* const u : guests) if (as<Suit>(u)) port::virtual_call<void>(b, 88, u);
                run("SuitHangout::hire", b, p);
            }
            if (kind == "Weapon01") for (const int32_t tech : {-1, 9, 2}) run("WeaponShop::set_tech", b, tech);
            if (kind != "Shack01") {
                port::virtual_call<void>(b, 59, 0.5f, 7);
                run("Building::take_attacker", b);
                run("Building::money", b);
                run("Building::add_money", b, 50);
                for (const float strength : {0.1f, 3.f, 1.f}) port::virtual_call<bool>(b, 96, strength);
                b->info->health = 1;
                port::virtual_call<int32_t>(b, 97);
                run("Building::blow_up_safe", b, guests[0]);
                compute(2);
            }
            for (Unit* const u : guests) if (u->container() == b) port::virtual_call<void>(b, 88, u);
            for (Unit* const u : guests) if (!u->container()) port::virtual_call<void>(b, 87, u);
            b->die();
            compute(5);
        }
    });
}
TEST_P(Creation, Vehicles) {
    play([] {
        load_level(GetParam());
        std::vector<ContainerThing*> cars;
        for (const char* const name : {"Vehicle020-mebus", "Vehicle021-spelersbus", "Vehicle022-Manta", "Vehicle023-Tram", "Vehicle025-golf", "Vehicle026-truck", "Vehicle036-2CV", "Vehicle038-bus2", "TransTrain"})
            for (const uint32_t direction : {5u, 1u, 3u}) {
                const auto [x, y] = free_place();
                cars.push_back(static_cast<ContainerThing*>(thing_of(spawn(name, x, y, direction, 0))));
            }
        for (ContainerThing* const t : cars) {
            Car* const c = car_of(t);
            std::vector<Unit*> people;
            for (const char* const name : {"InnocentDriver", "UnitBiker", "UnitRiotsquad", "UnitRat"}) {
                const auto [x, y] = free_place();
                people.push_back(static_cast<Unit*>(thing_of(spawn(name, x, y, 0, roll(0, 3)))));
            }
            for (Unit* const u : people) if (port::virtual_call<bool>(t, 90, u)) run("EnterThing", 0, u->info.get(), t->info.get());
            for (const int32_t move : {0, 15, 16, 17, 18, 19, 20, 21, 15}) {
                port::virtual_call<int32_t>(static_cast<Vehicle*>(c), 2, move);
                port::virtual_call<bool>(t, 57);
                compute(2);
            }
            run("Car::close_doors", c);
            for (Unit* const u : people) port::virtual_call<bool>(t, 89, u);
            run("Car::open_doors", c);
            const auto [x, y] = free_place();
            for (Unit* const u : people) if (u->container() == t) run("LeaveThing", 0, u->info.get(), x, y, 1, 3);
            for (Unit* const u : people) run("Pushable::push", &c->pushable, u);
            for (int i = 0; i < 40; ++i) run("Pushable::step", &c->pushable);
            text_of(t);
        }
        for (uint32_t kind = 0; kind < 9; ++kind) run("Car::cover_ground", car_of(cars[1]), kind);
        for (Thing* const t : Things(l()).all)
            if (t->info->building_kind == 10 && as<Baricade>(t)) for (int i = 0; i < 4; ++i) run("Baricade::open_or_close", t, Things(l()).units[0]), compute(30);
        for (int32_t mode = 0; mode < 9; ++mode)
            for (ContainerThing* const t : cars)
                if (auto* const d = static_cast<BusDriver*>(car_of(t)->driver.get()); d && base::part_of_class(d, ".?AVHLTBusDriver@@")) {
                    run("BusDriver::set_mode", d, mode);
                    for (int i = 0; i < 20; ++i) port::virtual_call<void>(d, 0);
                }
        Train* const train = static_cast<Train*>(car_of(cars[size_t(8 * 3)]));
        run("Train::add_passenger", train, 3);
        run("Train::add_passenger", train, 10);
        for (Thing* const t : Things::of(l(), Class::Pub)) train->station = t->info->number;
        train->thing.set_y(3);
        train->thing.set_x(80);
        for (int i = 0; i < 400; ++i) compute(1);
        run("TrainConductor::start_again", train->driver.get());
        run("Train::depart", train);
        for (int i = 0; i < 3; ++i) cars[size_t(i)]->die(), compute(20);
    });
}
TEST_P(Creation, Objects) {
    play([] {
        load_level(GetParam());
        for (const char* const name : {"Pushbox1", "Pushbox3", "Movebox", "Obst763_flowerfield", "Obst776-flowerfield", "Obst777-flowerfield", "Obst773", "Cup"}) {
            for (int i = 0; i < 3; ++i) {
                const auto [x, y] = free_place();
                Thing* const t = thing_of(spawn(name, x, y, uint32_t(roll(0, 7)), 0));
                Unit* const u = static_cast<Unit*>(thing_of(spawn(i == 1 ? "UnitBulch" : "UnitRat", x + 1, y, uint32_t(roll(0, 7)), i)));
                if (as<Baricade>(t)) {
                    run("Baricade::connect", t, i + 1);
                    run("Baricade::open_or_close", t, u);
                    compute(20);
                    run("Baricade::open_or_close", t, u);
                    if (i == 1) {                             // the original needs a target
                        Plan* const p = run_for<Plan>("make_planBaricade", 0);
                        p->target = t->info->x;
                        p->detail = t->info->y;
                        port::virtual_call<void>(u, 99, p);
                    }
                }
                if (as<Fence>(t)) run("Fence::connect", t, i + 1);
                if (auto* const p = as<Pushable>(t)) for (int k = 0; k < 60; ++k) k % 20 == 0 ? run("Pushable::push", p, u) : run("PushableThing::step", t);
                if (as<Cup>(t)) run("Cup::give", t, u->info->number);
                compute(20);
                MemoryStream s({}, 4096);
                port::virtual_call<bool>(t, 26, s.stream);
                s.stream->seek(0);
                port::virtual_call<bool>(t, 25, s.stream);
                port::virtual_call<bool>(t, 58, 0.1f);
                if (as<Cup>(t)) for (int k = 0; k < 14; ++k) port::virtual_call<bool>(t, 57);
                if (as<Cup>(t)) u->die(), compute(30);
                if (as<Fence>(t)) t->die();
                compute(5);
            }
        }
        for (const char* const name : {"Fire", "TearGas"})
            for (const int32_t radius : {0, 1, 3}) {
                auto* const c = run_for<TearGas>(std::string("create_") + name, 0);
                run(std::string(name) + "::set_radius", c, radius);
                run(std::string(name) + "::set_radius", c, radius + 1);
                run("TearGas::place", c, Things(l()).units[0]->info->x, Things(l()).units[0]->info->y);
                run(std::string(name) + "::mark", c, l()->map.get(), 1);
                c->duration = 2;
                for (int i = 0; i < 4; ++i) run(std::string(name) + "::step", c, l());
            }
        for (int i = 0; i < 10; ++i) for (const char* const name : {"KnowledgeMap::set_gas", "KnowledgeMap::set_fire"}) run(name, l()->map->strategy.get(), roll(-1, 60), roll(-1, 60), i % 2);
        auto* const t = run_for<Traffic>("create_Traffic", 0);
        run("Traffic::add_lane", t, 30, 40, 1, 60, 70, 40);
        for (int i = 0; i < 4; ++i) run("Traffic::send_car", t, t->lanes->begin()[i % 3].get(), l());
        for (int i = 0; i < 400; ++i) run("Traffic::step", t, l());
        for (const char* const part : {"lanes", "waiting"}) {
            MemoryStream s({}, 4096);
            run(std::string("Traffic::save_") + part, t, s.stream);
            s.stream->seek(0);
            run(std::string("Traffic::load_") + part, t, s.stream);
        }
        run("Traffic::stop", t, 1);
        run("Traffic::step", t, l());
    });
}
INSTANTIATE_TEST_SUITE_P(Levels, Creation, testing::Values(1, 5, 8));
} // namespace
} // namespace hgn::logic::test
