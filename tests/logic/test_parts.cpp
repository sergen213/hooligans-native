// Functions that need no running mission: constructors, tables, records in files, orders in packages.
#include "world.h"
#include "logic/orders.h"
#include "logic/player.h"
#include "logic/units.h"
#include "logic/weapons.h"
#include <algorithm>

namespace hgn::logic::test {
namespace {
const char* const kNames[] = {"", "x", "Somebody", "A much longer name than any other in this game has"};

TEST_F(LogicTest, WayPointArrayOwnsEachChainAndTheCountPrefix) {
    play([] {
        // Each module owns its vtable and consumes the entire allocation, including the count.
        const auto [first, last] = g_functions.equal_range("WayPoint::delete");
        for (const auto& module : {kProgramWays, kLogicWays}) {
            const auto entry = std::find_if(first, last, [&](const auto& item) {
                return std::string_view(item.second.module) == module.name;
            });
            ASSERT_NE(entry, last);
            for (const uint32_t flags : {2u, 3u}) {
                std::array<addr, 3> followers;
                const addr block = guest::alloc(4 + followers.size() * sizeof(WayPoint));
                guest::ref<uint32_t>(block) = uint32_t(followers.size());
                auto* const points = guest::ptr<WayPoint>(block + 4);
                for (size_t i = 0; i < followers.size(); ++i) {
                    construct(module, points + i, 1, 2, nullptr);
                    followers[i] = guest::to_guest(construct(module, memory<WayPoint>(), 3, 4, nullptr));
                    points[i].next = {followers[i]};
                }
                EXPECT_EQ(call(entry->second, block + 4, std::array{flags}), block + 4);
                for (const addr follower : followers) EXPECT_EQ(guest::alloc_size(follower), size_t(-1));
                EXPECT_EQ(guest::alloc_size(block), size_t(-1));
            }
        }
    });
}
TEST_F(LogicTest, Records) {
    play([] {
        load_level(1);
        for (int i = 0; i < 8; ++i) {
            const int32_t x = roll(-5, 99), y = roll(-5, 99), z = roll(-1, 1), direction = roll(0, 255), owner = roll(0, 4);
            for (const char* const name : {"ThingInfo::construct", "UnitInfo::construct", "ContainerInfo::construct"}) run(name, memory<char>(256), x, y, z, direction, owner);
        }
        for (const char* const name : {"ContainerInfo::construct_empty", "BuildingInfo::construct", "PubInfo::construct", "GroundMap::construct"}) run(name, memory<char>(256));
        for (const char* const name : {"make_thing_info", "make_unit_info", "make_leader_info", "make_container_info", "make_shack_info", "make_ground_map"}) run(name, 0);
        for (int i = 0; i < 4; ++i) {
            auto* const t = run_for<ThingInfo>("make_thing_info", 0);
            t->direction = uint8_t(i);
            for (int k = 0; k < 20; ++k) run("ThingInfo::AddWall", t, roll(-2, 2), roll(-2, 2), roll(0, 3) != 0);
            if (GroundMap* const g = t->ground.get()) {
                for (int32_t direction = 0; direction < 8; ++direction)
                    for (int32_t place = 0; place < g->count(direction); ++place) run("GroundMap::GetPoint", g, direction, place, memory<int32_t>(), memory<int32_t>());
                run("GroundMap::add", g, i, 3, 4);
            }
            run("ThingInfo::release", t);
        }
        auto* const leader = run_for<LeaderInfo>("make_leader_info", 0);
        auto* const pub = run_for<PubInfo>("PubInfo::construct", memory<PubInfo>());
        for (const char* const name : kNames) {
            run("LeaderInfo::SetName", leader, guest_text(name));
            run("PubInfo::SetName", pub, guest_text(name));
        }
        for (int i = 0; i < 80; ++i) {
            const int32_t kind = roll(0, 13);
            run("PubInfo::add_waiting", pub, kind);
            run("PubInfo::CountAvailableHC", pub, kind);
            if (i % 2) run("PubInfo::take_waiting", pub, roll(0, 13));
        }
        for (uint8_t* const count : {&pub->rats, &pub->bulches}) { *count = 255; for (int32_t kind = 0; kind < 14; ++kind) for (const char* const name : {"PubInfo::add_waiting", "PubInfo::take_waiting"}) run(name, pub, kind); }
        run("LeaderInfo::release", leader);
        run("PubInfo::release", pub);
        auto* const container = run_for<ContainerInfo>("make_container_info", 0);
        for (int i = 0; i < 30; ++i) {
            run("ContainerInfo::SetMaxItems", container, roll(-1, 12));
            run("ContainerInfo::add_content", container, roll(1, 6));
            run("ContainerInfo::is_full", container);
            run("ContainerInfo::GetMaxItems", container);
            run("ContainerInfo::GetContainedCount", container);
            run("ContainerInfo::GetContainedIDs", container);
            run("ContainerInfo::GetContainedID", container, roll(-1, 12));
            run("ContainerInfo::SetEntranceRel", container, roll(-3, 3), roll(-3, 3));
            run("ContainerInfo::relative_exit", container, memory<int32_t>(), memory<int32_t>());
            container->direction = uint8_t(i % 8);
            run("ContainerInfo::absolute_exit", container, memory<int32_t>(), memory<int32_t>());
            if (i % 3 == 2) run("ContainerInfo::remove_content", container, roll(1, 7));
        }
        run("BuildingInfo::is_suit_chick", container);
    });
}
TEST_F(LogicTest, Weapons) {
    play([] {
        Logic* const l = load_level(1);
        for (int i = 0; i < 4; ++i)
            run("Weapon::construct", memory<Weapon>(), roll(0, 100) / 100., roll(0, 100) / 70., roll(1, 90), roll(0, 60), roll(0, 5) / 2., roll(0, 20), i % 2, roll(0, 999), roll(0, 9), roll(0, 9));
        run("make_default_weapon", 0);
        for (int32_t number = -1; number < 100; ++number) {
            Weapon* const w = number < 0 ? nullptr : run_for<Weapon>("WeaponTable::find", l->weapons.get(), number);
            run("WeaponTable::number_of", l->weapons.get(), w);
            if (!w) continue;
            for (const char* const name : {"name", "uses_ammo", "attack_range", "impact_time", "projectile", "health_damage", "whole_damage", "consciousness_damage", "splash_range", "splash_kind", "execution_time", "price"})
                run(std::string("Weapon::") + name, w);
            for (const int32_t distance : {0, 1, 2, 5, 40}) run("Weapon::reaches", w, distance);
        }
        for (const char* const name : kNames) run("Weapon::rename", run_for<Weapon>("make_default_weapon", 0), guest_text(name));
        PriceList* const p = run_for<PriceList>("PriceList::construct", memory<PriceList>());
        run("PriceList::fill", p, guest_text("config.txt"));
        for (int32_t kind = 0; kind < 13; ++kind) {
            run("PriceList::unit_price", p, kind);
            for (const char* const name : {"GetUnitCost", "GetUnitArmor"}) run(name, 0, kind);
            for (int32_t grade = 0; grade < 4; ++grade) {
                for (const char* const name : {"GetWeaponHealthDamage", "GetWeaponConsDamage"}) run(name, 0, kind, grade);
                for (int32_t wanted = 0; wanted < 4; ++wanted) run("GetWeaponCost", 0, kind, grade, wanted);
            }
        }
        for (int32_t kind = 0; kind < p->building_count; ++kind) for (const char* const name : {"PriceList::building_value", "PriceList::building_factor"}) run(name, p, kind);
        for (const char* const name : {"GetBeerSlider", "AmmoCost()"}) run(name, 0);
        for (int32_t doses = 0; doses < 5; ++doses) run("GetDopeCost", 0, doses);
        for (const Unit* const u : Things(l).units) run("AmmoCost", 0, u->info->number);
        run("PriceList::end", p, 0);
        auto* const table = run_for<WeaponTable>("WeaponTable::construct", memory<WeaponTable>());
        run("WeaponTable::end", table);
    });
}
TEST_F(LogicTest, Plans) {
    play([] {
        load_level(1);
        std::vector<Plan*> all;
        for (const std::string& name : names_with("make_plan")) all.push_back(run_for<Plan>(name, 0));
        for (int i = 0; i < 3; ++i) run("Plan::construct", memory<Plan>(), roll(0, 99), roll(0, 99), roll(0, 100) / 40., i % 2);
        run("Plan::construct_empty", memory<Plan>());
        for (const std::string& name : names_with("copy_plan")) {
            Plan* const p = run_for<Plan>("make_plan" + name.substr(9), 0);
            p->target = roll(0, 500);
            p->detail = roll(0, 500);
            p->motivation = 0.75f;
            p->fast = roll(0, 1);
            run("Plan::add_sub_plan", p, run_for<Plan>("make_planGoto", 0));
            run(name, p);
        }
        for (size_t i = 0; i + 4 < all.size(); i += 4) {
            Plan* const p = all[i];
            run("Plan::copy_task", p, all[i + 1]);
            run("Plan::same_task", p, all[i + 1]);
            run("Plan::same_task", p, all[i + 2]);
            run("Plan::put_last", p, all[i + 1]);
            run("Plan::put_behind", p, all[i + 2]);
            run("Plan::add_first_sub_plan", p, all[i + 3]);
            run("Plan::add_first_sub_plan", p, run_for<Plan>("make_planGoto", 0));
            run("Plan::set_parent", p, all[all.size() - 1]);
            run("Plan::current", p);
            run("Plan::end_sub_plan", p->child.get());
            run("Plan::delete_parts", p);
        }
        CountedPlan* const c = run_for<CountedPlan>("make_planChant", 0);
        c->steps = 2;
        for (int i = 0; i < 4; ++i) run("Plan::count_down", c);
    });
}
TEST_F(LogicTest, Moves) {
    play([] {
        load_level(1);
        std::vector<Move*> all;
        for (const std::string& name : names_with("::construct")) {
            if (!name.starts_with("Move") && !name.starts_with("Car")) continue;
            if (name.starts_with("MoveStep")) continue;
            if (name.starts_with("MovePush")) { for (int32_t d = 0; d < 8; ++d) all.push_back(run_for<Move>(name, memory<char>(64), d)); }
            else all.push_back(run_for<Move>(name, memory<char>(64)));
        }
        for (Move* const m : all) {
            for (int i = 0; i < 6; ++i) {
                run("Move::set_duration", m, roll(0, 20), roll(0, 255));
                port::virtual_call<int32_t>(m, 27, roll(0, 20), roll(0, 7));
                for (const uint32_t slot : {28u, 29u}) port::virtual_call<int32_t>(m, slot, i);
            }
            for (const char* const name : kNames) run("Move::set_name", m, guest_text(name));
        }
        for (int32_t kind = 0; kind < 16; ++kind) run("Move::set_diagonal", run_for<Move>("MoveDiagonal::construct", memory<char>(64)), kind, 33);
        for (const char* const name : {"make_unit_moves", "make_thing_moves", "make_building_moves", "make_car_moves"}) run(name, 0);
    });
}
TEST_F(LogicTest, Cells) {
    play([] {
        load_level(1);
        auto* const m = memory<KnowledgeMap>();
        *m = *world()->map->strategy;
        m->cells = {};
        run("KnowledgeMap::create", m, 20, 13);
        for (int i = 0; i < 400; ++i) {
            const int32_t x = roll(-2, 21), y = roll(-2, 14);
            run("KnowledgeMap::set_cell", m, x, y, uint32_t(g_random()));
            run("KnowledgeMap::set_thing", m, roll(-2, 21), roll(-2, 14), roll(0, 0xffff));
            run("KnowledgeMap::set_sector", m, roll(-2, 21), roll(-2, 14), roll(0, 255));
            run("KnowledgeMap::set_covered", m, roll(-2, 21), roll(-2, 14), i % 2);
            run("KnowledgeMap::set_entrance", m, roll(-2, 21), roll(-2, 14), i % 2);
            for (const char* const name : {"cell", "thing", "sector", "is_blocked", "is_entrance", "is_covered", "has_bricks"}) run(std::string("KnowledgeMap::") + name, m, x, y);
        }
        for (const auto& [w, h] : {std::pair(25, 10), std::pair(7, 30), std::pair(7, 30)}) run("KnowledgeMap::resize", m, w, h);
    });
}

TEST_F(LogicTest, Packages) {
    play([] {
        load_level(1);
        for (const std::string& name : names_with("")) {
            const bool exported = name.starts_with("Generate") && name.contains("Order");
            if (!exported && !name.starts_with("pack_")) continue;
            const port::Binding& b = g_functions.find(name)->second;
            for (int i = 0; i < 3; ++i) {
                std::array<uint32_t, 8> a{};
                const bool has_kind = name == "pack_order" || name == "pack_place_order" || name == "pack_target_order";
                for (uint32_t k = 0; k < b.slots; ++k) a[k] = uint32_t(k == 0 ? roll(1, 60) : k == uint32_t(has_kind) ? roll(1, 4) : roll(0, 1)); // the last ones may be bool
                const uint32_t copy = run("CopyOrderPackage", 0, call(b, 0, {a.data(), b.slots}));
                run("DeleteOrderPackage", 0, copy);
            }
        }
        auto* const p = memory<OrderPackage>();
        for (const int32_t size : {0, 1, 9, 40}) {
            run("OrderPackage::Create", p, size, guest_text("some bytes that nobody ever looks at in this test"), size);
            run("OrderPackage::Destroy", p);
        }
    });
}
TEST_F(LogicTest, Players) {
    play([] {
        Logic* const l = load_level(1);
        for (const bool police : {false, true}) {
            const std::string prefix = police ? "PolicePlayer::" : "Player::";
            run(prefix + "construct", memory<PolicePlayer>());
            Player* const p = run_for<Player>(police ? "make_police_player" : "make_player", 0);
            run(prefix + "start", p, 2);
            p->old_money = 77;
            for (int i = 0; i < 20; ++i) p->selection->append(i);
            Player* const other = run_for<Player>(police ? "make_police_player" : "make_player", 0);
            run("Player::copy", other, p);
            MemoryStream s({}, 16);
            run(prefix + "after_loading", p, s.stream);
            run("Player::pay", other, -30);
            run("Player::pay", other, 30);
            run("Player::pay", other, 0);
            for (const int32_t which : {0, 1, 35, 36, 37, 50}) {
                run("Player::param", other, which);
                run("Player::add", other, which, 3);
                run("Player::set", other, which, which % 3);
            }
            run("Player::params", other);
            run("Player::money", other);
            run("Player::leader_places", other);
            run("Player::end", other);
        }
        run("LogicPlayer", 0, 4);
        run("player_count", l);
        run("GetPlayerCount", 0);
        for (int32_t player = 0; player < 7; ++player) for (const int32_t which : {1, 13, 35}) run("GetPlayerParam", 0, player, which);
    });
}

// What a function writes, it reads again. Objects of all classes that the file format knows, with values of their own.
TEST_F(LogicTest, Members) {
    play([] {
        Logic* const l = load_level(1);
        const auto class_named = [](const char* name) { return base::find_class(base::kLogic, name); };
        const auto round = [](base::XIIIObject* o, const std::string& name) {
            MemoryStream s({}, 1 << 20);
            EXPECT_TRUE(base::save_object(base::kLogic, o, s.stream, 0)) << name;
            s.stream->seek(0);
            EXPECT_TRUE(base::load_object(base::kLogic, s.stream, nullptr)) << name;
        };
        // The members of one class are written to one stream and read from it, each function called alone.
        struct Kind { const char *type, *name; };
        for (const Kind k : {Kind{"BuildingInfo", "BuildingInfo"}, {"Fire", "HLPropagatorFire"}, {"TearGas", "HLPropagatorTearGas"}, {"Sector", "HLSector"}, {"SectorBorder", "HLSectorBorder"},
                 {"Baricade", "HLTBaricade"}, {"BusDriver", "HLTBusDriver"}, {"Cup", "HLTCup"}, {"Fence", "HLTLvl11Fence"}, {"Pub", "HLTPub"}, {"SuitHangout", "HLTSuitHangout"},
                 {"TrainConductor", "HLTTrainConducter"}, {"InnocentDriver", "HLUnitInnocentDriver"}, {"ShopOwner", "HLUnitShopOwner"}, {"Supporter", "HLUnitSupporter"}, {"Vertex", "HLVertex"},
                 {"Weapon", "HLWeapon"}, {"LeaderInfo", "LeaderInfo"}, {"Police", "Police"}, {"CountedPlan", "PsychicPlanChant"}, {"Plan", "PsychicPlanItem"}, {"PubInfo", "PubInfo"}, {"ShackInfo", "ShackInfo"},
                 {"ThingInfo", "ThingInfo"}, {"UnitInfo", "UnitInfo"}, {"VehicleInfo", "VehicleInfo"}, {"ContainerInfo", "ContainerInfo"}, {"Player", "CPlayer"}, {"Unit", "HLUnit"}, {"Thing", "HLThing"}}) {
            base::Class* const c = class_named(k.name);
            EXPECT_TRUE(c) << k.name;
            if (!c) continue;
            // Drivers have a part in front of the object that the file knows; the functions take the address of the whole.
            const bool driver = std::string_view(k.type) == "BusDriver" || std::string_view(k.type) == "TrainConductor";
            base::XIIIObject* const o = c->create();
            uint8_t* const whole = reinterpret_cast<uint8_t*>(o) - (driver ? sizeof(DriverPart) : 0);
            for (const std::string& name : names_with(std::string(k.type) + "::save_")) {
                if (!name.starts_with(k.type) || name == "Thing::save_info" || name == "Unit::save_move") continue; // whole objects, see below
                if (name == "ThingInfo::save_action") static_cast<ThingInfo*>(o)->action = Things(l).all[0]->info->action; // a thing in the game always does something
                MemoryStream s({}, 4096);
                for (int i = 0; i < 2; ++i) run(name, whole, s.stream);
                s.stream->seek(0);
                run(std::string(k.type) + "::load_" + name.substr(name.find("::save_") + 7), whole, s.stream);
            }
        }
        for (const char* const name : {"BuildingInfo", "HLPropagatorFire", "HLPropagatorTearGas", "HLWeapon", "LeaderInfo", "PubInfo", "ShackInfo", "PsychicPlanChant", "PsychicPlanOut", "PsychicPlanGoto", "PsychicPlanPatroll", "CPlayer", "HLPlayerPolice"})
            if (base::Class* const c = class_named(name)) {
                base::XIIIObject* const o = c->create();
                if (std::string_view(name).ends_with("Info")) static_cast<ThingInfo*>(static_cast<GameObject*>(o))->action.value = move_table(MoveTable::Things)->begin()[0].value; // the original needs one
                round(o, name);
            }
        // Whole things as they are in the mission, and their records.
        for (int i = 0; i < 3; ++i) {
            for (const Thing* const t : Things(l).all) {
                if (t->info->number % 7 == i) round(t->info.get(), "record");
                if (t->info->number % 7 == i) round(const_cast<Thing*>(t), "thing");
            }
            compute(30);
        }
        // The functions of the properties are called by the loader through a table that has no original in it.
        MemoryStream s({}, 1 << 22);
        EXPECT_TRUE(base::save_object(base::kLogic, l, s.stream, 0));
        s.stream->seek(0);
        EXPECT_TRUE(base::load_object(base::kLogic, s.stream, nullptr));
    });
}
} // namespace
} // namespace hgn::logic::test
