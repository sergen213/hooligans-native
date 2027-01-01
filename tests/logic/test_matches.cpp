// Matches between players, the end of a player's game, and functions that nothing in the levels reaches.
#include "world.h"
#include "base/text.h"
#include "logic/player.h"
#include "logic/units.h"
#include "logic/world.h"
#include <algorithm>
#include <cctype>
#include <set>
#include <string>

namespace hgn::logic::test {
namespace {
Numbers* numbers(std::initializer_list<int32_t> values) {
    Numbers* const n = memory<Numbers>();
    initialize(*n);
    for (const int32_t v : values) n->append(v);
    return n;
}
class Matches : public InLevel {};
TEST_P(Matches, Rules) {
    play([] {
        const int type = GetParam();
        for (const int32_t players : {2, 4}) {
            load_level(1);
            const Place a = free_place(), b = free_place(), c = free_place(), d = free_place(), cup = free_place();
            Numbers* const places = players == 2 ? numbers({a.x, a.y, b.x, b.y, cup.x, cup.y}) : numbers({a.x, a.y, b.x, b.y, c.x, c.y, d.x, d.y, cup.x, cup.y});
            run("LogicSetupMultiPlayerGame", 0, type, players, numbers({roll(1, 3), 5000, players == 2 ? 1 : 0, players == 2 ? 20 : 0}), places);
            compute(60);
            run("CheetPlayerParam", 0, 1, 1, 777);
            run("Logic::stop_traffic", world(), 0);
            run("Logic::stop_traffic", world(), 1);
            run("Logic::surrender", world(), players == 2 ? 1 : 5);
            compute(60);
            run("Logic::announce_result", world(), 2, 0, world()->players->find(2)->params.get());
            run("Logic::announce_result", world(), 1, 1, world()->players->find(1)->params.get());
            run("CheetPlayerParam", 0, 2, 14, type % 2);
            compute(20);
        }
    });
}
INSTANTIATE_TEST_SUITE_P(Types, Matches, testing::Range(0, 7));

TEST_P(InLevel, Endings) {
    play([] {
        for (const int32_t player : {1, 2}) {
            Logic* const l = load_level(GetParam());
            if (!l->player(player)) continue;
            run("Logic::surrender", l, player);
            run("Logic::stop_traffic", l, 1);
            compute(80);
        }
    });
}
// Every name that a level has, as it is and in other letters: some comparisons ignore the case and others do not.
class Names : public InLevel {};
TEST_P(Names, Creation) {
    play([] {
        Logic* l = load_level(GetParam());
        std::set<std::string> names;
        for (int32_t i = 0; i < l->names.count; ++i) if (const char* const name = picture_name(l, i); name && *name) names.insert(name);
        const std::set<std::string> real = names;
        for (std::string name : real) {
            std::ranges::transform(name, name.begin(), [](unsigned char c) { return char(std::toupper(c)); });
            names.insert(name);
            std::ranges::transform(name, name.begin(), [](unsigned char c) { return char(std::tolower(c)); });
            names.insert(name);
        }
        int made = 0;
        for (const std::string& name : names) {
            if (++made % 60 == 0) l = load_level(GetParam()); // room for more
            const Place p = free_place();
            char* const text = guest_text(name);
            auto* const info = run_for<ThingInfo>("create", l, text, p.x, p.y, 0, made % 4 * 2, made % 3);
            run("CreateThingInfo", 0, p.x, p.y, 0, 2, made % 3, text);
            if (!info || !info->number) continue;
            Thing* const t = l->thing(info->number);
            run("Thing::after_loading", t);
            if (Unit* const u = as<Unit>(t)) run("spawn_unit_inside", l, u->info->picture, 1, Things(l).buildings.at(0));
        }
    });
}
INSTANTIATE_TEST_SUITE_P(Levels, Names, testing::Range(1, 12));
TEST_F(LogicTest, PropertyListGrowth) {
    play([] {
        auto* const properties = memory<base::Array>();
        *properties = {};
        properties->step = 4;
        const auto grow = [&](int32_t delta) { return uint8_t(run("PropertyList::grow", properties, delta)); };
        ASSERT_TRUE(grow(2));
        ASSERT_EQ(properties->count, 2);
        ASSERT_EQ(properties->capacity, 4);
        auto* const texts = reinterpret_cast<base::Text*>(properties->data.get());
        texts[0].length = 3;
        texts[1].length = 7;
        ASSERT_TRUE(grow(-1));
        EXPECT_EQ(texts[0].length, 3);
        EXPECT_EQ(texts[1].length, 0);
        ASSERT_TRUE(grow(-1));
        EXPECT_EQ(properties->count, 0);
        EXPECT_EQ(properties->capacity, 4);
        ASSERT_TRUE(grow(1));
        EXPECT_FALSE(grow(INT32_MAX));            // wraps to a negative count, releasing the entire array
        EXPECT_FALSE(properties->data);
        EXPECT_EQ(properties->capacity, 0);
        EXPECT_EQ(properties->count, 0);
    });
}

TEST_F(LogicTest, WaypointDistances) {
    play([] {
        EXPECT_EQ(run("way_distance", 0, 0, 0, 300, 400), 500u);
        EXPECT_EQ(run("way_distance", 0, 0, 0, 4, 4), 5u);
        EXPECT_EQ(run("way_distance", 0, 0, 0, 32768, 32768), 0u);
        EXPECT_EQ(run("way_distance", 0, 0, 0, 65536, 7), 7u);
        EXPECT_EQ(run("way_distance", 0, INT32_MIN, 0, INT32_MAX, 0), 1u);

        auto* const previous = memory<WayPoint>();
        auto* const current = memory<WayPoint>();
        *previous = *current = {};
        previous->behind = INT32_MAX;
        current->previous = {guest::to_guest(previous)};
        current->x = 3;
        current->y = 4;
        auto* const points = memory<PointList>();
        *points = {};
        points->step = 16;
        points->add(previous);
        points->add(current);
        run("PointList::~PointList", points);
        EXPECT_FALSE(points->data);
        EXPECT_EQ(points->count, 0);
        EXPECT_EQ(points->capacity, 0);
        // Releasing the list must leave its points and their links usable.
        EXPECT_EQ(int32_t(run("WayPoint::length_so_far", current)), INT32_MIN + 4);
    });
}

TEST_F(LogicTest, Arrays) {
    play([] {
        Logic* const l = load_level(1);
        ThingSector* const all = l->map->things.get()->get();
        Numbers* const found = numbers({});
        const Things things(l);
        for (int i = 0; i < 60; ++i) {
            const int32_t x = roll(0, 90), y = roll(0, 90), range = roll(1, 20);
            run("ThingSector::things_within", all, x, y, range, 0, found);
            run("ThingSector::things_around", all, any(things.units), range, 0, found);
            run("ThingSector::nearest_unit", all, x, y);
            run("way_distance", 0, x, y, roll(0, 90), roll(0, 90));
        }
        run("Numbers::Numbers", memory<char>(64), 5, 3);
        run("Numbers::Numbers", memory<char>(64), 0, 0);
        run("Numbers::Numbers(0)", memory<char>(64));
        run("Names::Names", memory<char>(64), 4, 32);
        Numbers* const n = numbers({4, 7, 9});
        int32_t* const value = memory<int32_t>();
        *value = 5;
        run("Numbers::insert", n, 1, 2);
        for (const int32_t place : {0, 2, 6, 99, -1}) run("Numbers::insert_value", n, place, value);
        run("Numbers::append_value", n, value);
        for (const auto& [a, b] : {std::pair{1, 2}, {2, 1}, {-5, 7}, {3, 3}}) run("compare_numbers", 0, &(*numbers({a}))[0], &(*numbers({b}))[0]);
        run("set_radians", 0);
        run("GetFrameSpeed", 0);
        run("GetTechLevel", 0);
        run("Brain::add_to_accumulator", &things.units[0]->brain, 0.25f, 0);
        run("Brain::dispatch_add_to_accumulator", &things.units[0]->brain, 0.25f, 0);
        SectorPath* const route = guest::ptr<SectorPath>(run("create_SectorPath", 0));
        Numbers* const ways = numbers({3, 1, 4, 1, 5});
        route->reserved_8 = ways->data.value;
        route->reserved_c = uint32_t(ways->count);
        MemoryStream s({}, 256);
        run("SectorPath::save", route, s.stream);
        s.stream->seek(0);
        run("SectorPath::load", route, s.stream);
        const Things again(l);
        for (Unit* const u : again.units)
            if (as<HardCore>(u)) run("HardCore::has_plan", u), run("Thing::is_alive", u);
        for (Thing* const f : Things::of(l, Class::Fence)) run("Fence::sides", f, memory<int32_t>(), memory<int32_t>(), memory<int32_t>(), memory<int32_t>());
    });
}
} // namespace
} // namespace hgn::logic::test
