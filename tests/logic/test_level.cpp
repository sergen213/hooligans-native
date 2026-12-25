// Functions that work on a running mission, with its own things and random places and numbers. Every level of the game takes part, because
// no single one has all kinds of buildings and people.
#include "world.h"
#include "logic/orders.h"
#include "logic/player.h"
#include "logic/units.h"
#include "logic/world.h"

namespace hgn::logic::test {
namespace {
constexpr int32_t kPolice = 3;                    // the number of that player in all missions
struct Place { int32_t x, y; };
KnowledgeMap& cells() { return *world()->map->strategy; }
Place place() { return {roll(0, cells().width - 1), roll(0, cells().height - 1)}; }
Place near(const Thing* t) { return {t->info->x + roll(-4, 4), t->info->y + roll(-4, 4)}; }
Place walkable() {
    for (;;) if (const Place p = place(); !cells().is_blocked(p.x, p.y) && !cells().is_covered(p.x, p.y)) return p;
}
int32_t* number() {                               // a place for a result; two in one call are never the same, like those of all callers in the game
    static int32_t* const places = memory<int32_t>(64);
    static uint32_t next = 0;
    return places + next++ % 8;
}

void read_map() {
    Map* const m = world()->map.get();
    const Things all(world());
    for (int i = 0; i < 200; ++i) {
        const auto [x, y] = place();
        for (const char* const name : {"thing_at", "thing_with_origin"}) run(name, world(), x, y);
        run("Map::is_open", m, x, y);
        run("Map::number_at", m, x, y);
        run("Map::nearest_unit", m, x, y);
        run("distance", 0, x, y, roll(0, 60), roll(0, 60));
        run("direction_to", 0, x, y, i % 8, roll(0, 60), roll(0, 60));
    }
    auto* const found = memory<Numbers>();
    initialize(*found);
    for (int i = 0; i < 30; ++i) {
        const Unit* const u = any(all.units);
        const auto [x, y] = near(u);
        run("Map::things_within", m, x, y, roll(0, 25), 0, found);
        run("Map::things_around", m, u, roll(0, 25), 0, found);
        run("Map::things_in_sector", m, roll(0, 9), found);
        run("Map::neighbour", m, u, roll(-1, 1), roll(-1, 1));
        if (!all.containers.empty()) run("Map::neighbour_of_vehicle", m, any(all.containers), roll(-1, 1), roll(-1, 1));
        run("distance_to_thing", 0, u->info->number, x, y);
        run("direction_to_thing", 0, u->info->number, x, y, i % 8);
        run("nearest_cell", 0, any(all.all), x, y, number(), number());
    }
    run("Map::cells", m);
    run("free_number", world());
}

// ---- ways -----------------------------------------------------------------------------------------------
void find_ways() {
    KnowledgeMap& map = cells();
    guest::ref<addr>(port::place("hooligans", kProgramWays.sectors)) = map.sectors.value; // the program has the same functions
    auto* const all = static_cast<Sectors*>(map.sectors.get());
    for (int32_t i = -1; i <= all->sectors->size(); ++i) {
        for (const char* const name : {"sector", "border", "vertex"}) run(std::string("Sectors::") + name, all, i);
        Sector* const s = all->sector(i);
        run("Sectors::id_of", all, s);
        if (!s) continue;
        for (int32_t k = 0; k < s->borders->count; ++k) {
            SectorBorder* const b = run_for<SectorBorder>("Sector::border", s, k);
            run("Sector::connect", s, 9999, b);
            run("Sectors::index_of", all, b);
            run("SectorBorder::index", b);
            b->id = -1;
            run("SectorBorder::index", b);
            run("SectorBorder::middle", b, number(), number(), all);
            run("SectorBorder::touches", b, i);
            run("SectorBorder::touches", b, i + 1);
            for (const char* const who : {"walk", "drive", "shoot", "throw"}) run(std::format("SectorBorder::is_open({})", who), b);
            const uint8_t open = b->open;
            for (const char* const who : {"walk", "drive", "shoot", "throw"}) for (const int on : {1, 0}) run(std::format("SectorBorder::set_open({})", who), b, on);
            b->open = open;
        }
    }
    for (const char* const module : {"hooligans", "logix"}) {
        // One finder for each program: its objects have tables of that program.
        const auto own = [&](std::string_view name) -> const port::Binding* {
            const auto [first, last] = g_functions.equal_range(name);
            for (auto i = first; i != last; ++i) if (std::string_view(i->second.module) == module) return &i->second;
            return nullptr;
        };
        const auto use = [&](std::string_view name, auto* self, auto... args) -> uint32_t {
            const port::Binding* const b = own(name);
            if (!b) return 0;
            const std::array<uint32_t, sizeof...(args) + 1> words{word(args)..., 0};
            return call(*b, word(self), {words.data(), sizeof...(args)});
        };
        auto* const finder = memory<PathFinder>();
        use("PathFinder::construct", finder);
        use("PathFinder::use", finder, &map);
        for (int i = 0; i < 40; ++i) {
            const Place from = walkable(), to = i % 5 ? walkable() : place();
            const addr points = use("PathFinder::find", finder, from.x, from.y, to.x, to.y);
            use("PathFinder::find", finder, from.x, from.y, to.x, to.y);
            use("PathFinder::known", finder, from.x, from.y, to.x, to.y);
            use("PathFinder::known", finder, from.x + 1, from.y, to.x, to.y - 1);
            use("PathFinder::find_road", finder, from.x, from.y, to.x, to.y);
            for (const int shooting : {0, 1}) {
                use("PathFinder::find_into_range", finder, from.x, from.y, to.x, to.y, roll(2, 12), shooting);
                use("PathFinder::known_into_range", finder, from.x, from.y, to.x, to.y);
            }
            for (WayPoint* p = guest::ptr<WayPoint>(points); p; p = p->next.get()) {
                for (const char* const name : {"length_so_far", "length_left", "sector_ahead", "sector_behind"}) use(std::string("WayPoint::") + name, p);
                if (p->previous) use("WayPoint::rate_again", p);
                use("WayPoint::rate", p, to.x, to.y);
                if (!p->border || !p->next || !p->previous || !p->previous->border) continue;
                use("WayPoint::straighten", p, all);
                use("WayPoint::pull_to_line", p, all, from.x, from.y, to.x, to.y);
                use("WayPoint::sees", p, all, to.x, to.y);
                WayPoint* const copy = guest::ptr<WayPoint>(use("WayPoint::copy", memory<WayPoint>(), p));
                use("WayPoint::connect", copy, p->previous.get());
            }
            Way* const way = guest::ptr<Way>(use("PathFinder::search", finder, from.x, from.y, to.x, to.y));
            for (Way* const w : {way, guest::ptr<Way>(use("PathFinder::search_road", finder, from.x, from.y, to.x, to.y)), guest::ptr<Way>(use("PathFinder::search_into_range", finder, from.x, from.y, to.x, to.y, 6, i % 2))}) {
                if (!w) continue;
                for (const char* const name : {"start_sector", "goal_sector"}) use(std::string("Way::") + name, w, &map);
                use("Way::start", w);
                use(i % 2 ? "PathFinder::keep" : "PathFinder::keep_into_range", finder, w);
            }
        }
        use("PathFinder::forget", finder);
        use("PathFinder::destruct", finder);
        for (int32_t i = 0; i < std::min(all->borders->size(), 30); ++i) {
            SectorBorder* const b = all->border(i);
            if (!b || !b->left || !b->right) continue;
            WayPoint* const start = guest::ptr<WayPoint>(use("WayPoint::construct", memory<WayPoint>(), 3, 4, nullptr));
            WayPoint* const p = guest::ptr<WayPoint>(use("WayPoint::construct(border)", memory<WayPoint>(), b));
            use("WayPoint::begin", p, start, b->left->id);
            use("WayPoint::begin", p, start, b->right->id);
            use("PathFinder::may_pass", finder, p, start, 5, 20, 20, i % 2);
            auto* const list = memory<PointList>();
            static_cast<base::Array&>(*list) = {};
            list->step = 10;
            list->add(p);
            for (int k = 0; k < 4; ++k) {
                WayPoint* const other = guest::ptr<WayPoint>(use("WayPoint::construct(border)", guest::ptr<WayPoint>(base::allocate(sizeof(WayPoint))), b));
                use("WayPoint::rate", other, roll(0, 40), roll(0, 40));
                use("PointList::add_sorted", finder, other, list);
            }
            use("PointList::same_border", finder, start, list);
            use("compare_points", static_cast<void*>(nullptr), list->data.get(), list->data.get() + 4);
            Way* const w = guest::ptr<Way>(use("Way::construct", memory<Way>()));
            use("Way::set", w, p);
            if (std::string_view(module) == "logix") use("Way::reverse", w);
            use("Way::destruct", w);
        }
    }
}

// ---- units ----------------------------------------------------------------------------------------------
void ask_units() {
    const Things all(world());
    for (Unit* const u : all.units) if (world()->time == 0 && u->info->number % 4 == 0) run("Unit::feel", u); // later somebody in sight may be gone, and the original needs him
    for (Unit* const u : all.units) {
        const uint32_t n = uint32_t(u->info->number);
        if (n % 4) continue;
        for (const char* const name : {"temper", "timidity", "thirst", "craving", "endurance"}) run(std::string("Character::") + name, u);
        for (const char* const name : {"goal"}) run(std::string("Unit::") + name, u, number(), number());
        for (const char* const name : {"weapon_in_hand", "fist", "kick", "ammo", "has_cup", "stands_on_bricks", "heat", "strength", "look_around", "hesitate"}) run(std::string("Unit::") + name, u);
        const Unit* const other = any(all.units);
        run("Unit::attitude", u, other->info->number);
        run("Unit::balance_around", u, roll(-1, 1), roll(-1, 1));
        const auto [x, y] = near(u);
        run("Unit::rate_directions", u, memory<float>(32), x, y);
        run("Unit::no_move", u, 1, 2);
        run("Unit::no_move(5)", u, 1, 2, 3, 4, 5);
        run("Brain::seen", &u->brain, 0);
        run("Brain::notice", &u->brain, 0);
        run("DebugGetPlan", 0, u);
        run("DebugGetCurrMove", 0, u);
        run("DebugGetThing", 0, n);
        run("GetCurrMove", 0, n);
        for (int32_t i = 0; i < 31; i += 10) run("Unit::move_at", u, i);
    }
    for (Thing* const t : all.all) {
        if (t->info->number % 5) continue;
        run("Thing::move_at", t, 0);
        if (auto* const c = as<ContainerThing>(t)) {
            run("ContainerThing::exit", c, number(), number());
            run("ContainerThing::has_room", c, all.units[0]);
            for (const int32_t i : {-1, 0, 1, 50}) for (const char* const name : {"ContainerThing::occupant", "ContainerThing::occupant_number"}) run(name, c, i);
            run("ContainerThing::occupants", c);
            run("ContainerThing::set_most", c, 20);
        }
    }
}
void change_units() {
    const Things all(world());
    for (int i = 0; i < 60; ++i) {
        Unit* const u = any(all.units);
        if (!(u->info->status & status::kAlive)) continue;
        const Thing* const t = any(all.all);
        const int32_t n = t->info->number;
        const float motivation = float(roll(1, 40)) / 20;
        const auto [x, y] = near(u);
        run("Unit::scare", u, float(roll(0, 10)) / 50, roll(0, 5));
        run("Unit::scare_silently", u, float(roll(0, 10)) / 50, 0, 0);
        run("Unit::daze", u, float(roll(0, 10)) / 100);
        run("Unit::drink", u, roll(0, 2));
        run("Unit::add_ammo", u, 2);
        run("Unit::use_ammo", u);
        run("Unit::set_ammo", u, roll(0, 1));
        run("Unit::use_ammo", u);
        run("Unit::breathe_gas", u);
        run("Unit::sober_up", u);
        run("Unit::never_bored", u);
        run("Unit::take_cup", u);
        run("Unit::lose_cup", u);
        run("Unit::lose_brick", u);
        run("Brain::noticed", &u->brain, n, roll(0, 12), motivation);
        run("Brain::see", &u->brain, n);
        run("Brain::set_wait", &u->brain, roll(0, 9));
        run("Unit::walk_towards", u, motivation, x, y, i % 2, roll(0, 3));
        run("Unit::step_aside", u, motivation, x, y);
        if (u->owner()) run("Unit::walk_off_the_map", u, x, y);
        for (const char* const name : {"walk_to_thing", "flee_from", "walk_away", "dodge"}) run(std::string("Unit::") + name, u, motivation, n, i % 2);
        if (as<ContainerThing>(const_cast<Thing*>(t))) run("Unit::walk_in", u, motivation, n, i % 2);
        if (!all.officers.empty() && as<Police>(u)) run("Unit::follow_officer", u, motivation, any(all.officers)->info->number, i % 2);
        forget_lost_things();
        run("Unit::react", u);
        run("Unit::idle", u);
        run("Unit::cancel_plans", u);
        run("Unit::calm", u, 0);
        forget_lost_things();
        run("Brain::think_at_once", &u->brain);
        run("Unit::get_bored", &u->brain);
        run("alert", world(), n, u->info->number, roll(0, 9), motivation);
        run("show_police_sign", world(), u);
        run("show_sign", world(), u, 3, 4);
    }
    for (const char* const begin : {"MoveFlirt::construct", "MoveRave::construct", "MoveChant::construct", "MoveAmbient::construct"}) {
        Move* const m = run_for<Move>(begin, base::allocate(sizeof(Move)));
        const std::string name = std::string(begin).substr(0, std::string(begin).find(':')) + "::begin";
        for (int i = 0; i < 6; ++i) run(name, m, any(all.units), world());
    }
    for (Unit* const u : all.men) {
        if (as<Chick>(u)) run("hear_flirt", world(), u);
        if (as<Leader>(u)) run("hear_chant", world(), u);
    }
}

// ---- plans ----------------------------------------------------------------------------------------------
// Every kind of plan with every kind of target: works it out, and then goes the first step.
void follow_plans(const std::string& plan) {
    const Things all(world());
    for (int i = 0; i < 14; ++i) {
        Unit* const u = any(i % 3 == 0 && !all.officers.empty() ? all.officers : i % 3 == 1 && !all.men.empty() ? all.men : all.units);
        if (!(u->info->status & status::kAlive) || (u->owner() != 0 && !world()->player(u->owner()))) continue;
        if (plan.ends_with("AttackShoot") && as<ShopOwner>(u)) continue; // he shoots only at those who attacked him; without any the original crashes
        Plan* const p = run_for<Plan>(plan, 0);
        const bool to_place = plan.ends_with("Goto") || plan.ends_with("Patrol") || plan.ends_with("Place") || plan.ends_with("TearGas") || plan.ends_with("Cordon") || plan.ends_with("Charge") || plan.ends_with("Bomb")
            || plan.ends_with("Arrested") || plan.ends_with("Out");
        const Place at = near(u);
        p->target = to_place ? at.x : any(i % 2 && !all.buildings.empty() ? std::vector<Thing*>(all.buildings.begin(), all.buildings.end()) : all.all)->info->number;
        if (to_place) p->detail = at.y;
        if (plan.ends_with("Baricade")) p->detail = roll(0, 7); // the direction to push it
        if (plan.ends_with("BringIn")) {
            if (!as<Police>(u)) continue;
            static_cast<Police*>(u)->worst_unit = any(all.units)->info->number; // the original needs somebody
        }
        p->motivation = 1.5f;
        p->fast = i % 2;
        u->set_plan(p);
        for (int step = 0; step < 6 && (u->info->status & status::kAlive); ++step) {
            u->brain.wait = 0;
            run("Brain::think", &u->brain);
        }
        compute(2);
    }
}

// ---- orders ---------------------------------------------------------------------------------------------
void give_orders() {
    const Things all(world());
    if (all.men.empty()) return;
    int32_t team = 0;
    for (Unit* const u : all.men) if (u->owner() > 0 && world()->player(u->owner()) && u->owner() != kPolice) team = u->owner();
    if (!team) return;
    Player* const p = world()->player(team);
    p->pay(100000);
    const auto accept = [](uint32_t package) { run("AcceptOrder", 0, package); };
    const auto select_all = [&] { accept(run("pack_group_selection", 0, team, kWholeTeam, 0, 1)); };
    for (int32_t i = 0; i < 4; ++i) for (const char* const name : {"Player::select_group", "Player::deselect_group", "Player::select_only_group"}) run(name, p, i);
    run("Player::leader_number", p, 1);
    run("Player::selected", p, 0);
    run("Player::select_only", p, all.men[0]->info->number);
    run("Player::select", p, any(all.men)->info->number);
    run("Player::deselect", p, all.men[0]->info->number);
    if (Player* const police = world()->player(kPolice))
        for (int32_t i = 1; i <= static_cast<PolicePlayer*>(police)->officers->count; ++i)
            for (const char* const name : {"PolicePlayer::select_group", "PolicePlayer::select_only_group", "PolicePlayer::deselect_group"}) run(name, police, i);
    std::vector<Thing*> houses;
    for (const Class c : {Class::SexShop, Class::SuitHangout, Class::DopeHouse, Class::Warehouse, Class::WeaponShop, Class::Pub, Class::Bank}) for (Thing* const t : Things::of(world(), c)) houses.push_back(t);
    for (Thing* const house : houses) {
        const int32_t h = house->info->number;
        select_all();
        for (const char* const name : {"pack_buy_suit", "pack_buy_pleasure", "pack_buy_dope", "pack_upgrade"}) accept(run(name, 0, team, h));
        for (int i = 0; i < 3; ++i) {
            const int32_t u = any(all.men)->info->number;
            for (const char* const name : {"pack_buy_whore", "pack_buy_pleasure_unit", "pack_upgrade_unit", "pack_buy_ammo"}) accept(run(name, 0, team, h, name == std::string_view("pack_buy_whore") ? int32_t(i) : u));
            if (!all.leaders.empty()) accept(run("pack_buy_dope_leader", 0, team, h, any(all.leaders)->info->number, i + 1));
        }
        for (int32_t kind = 1; kind < 13; ++kind) if (as<Pub>(house)) accept(run("pack_buy", 0, team, h, kind)), accept(run("pack_buy", 0, team, kind, h));
        if (as<Pub>(house)) accept(run("pack_give_beer", 0, team, h, 2)), accept(run("pack_give_beer", 0, team, 2, h));
    }
    for (const std::string& name : names_with("Generate")) {
        if (name.contains("Buy") || name.contains("Selection") || name.contains("Upgrade") || name.contains("Beer") || name.contains("Surrender")) continue;
        select_all();
        const uint32_t slots = g_functions.find(name)->second.slots;
        const Place at = near(any(all.men));
        const int32_t target = any(all.all)->info->number;
        switch (slots) {
        case 2: accept(run(name, 0, team, name.contains("AddToGroup") && !all.leaders.empty() ? any(all.leaders)->info->number : 0)); break;
        case 3: accept(run(name, 0, team, 0, 1)); accept(run(name, 0, team, 1, 0)); break;
        case 4: accept(run(name, 0, team, target, 0, 1)); break;
        case 5: accept(run(name, 0, team, at.x, at.y, 0, 1)); break;
        }
        for (Unit* const u : all.men) if (u->info->status & status::kAlive) u->brain.wait = 0;
        compute(3);
    }
    if (!all.leaders.empty()) {
        Leader* const l = static_cast<Leader*>(any(all.leaders));
        run("Leader::add_dope", l, 3);
        run("Leader::rename", l, guest_text("Somebody else"));
        for (int i = 0; i < 12; ++i) {
            Unit* const u = any(all.men);
            run("Leader::hand_out_dope", l, u);
            run("Leader::forget", l, u);
            run("Leader::adopt", l, u);
            run("Player::follow", p, u, i % 3);
        }
    }
}

// ---- doors, and things that move ------------------------------------------------------------------------
void use_doors() {
    const Things all(world());
    for (Unit* const u : all.men) {
        if (all.buildings.empty() || !(u->info->status & status::kAlive) || !world()->player(u->owner())) continue;
        ContainerThing* const b = any(all.buildings);
        if (!u->container()) {
            const auto [x, y] = near(b);
            run("enter_door", world(), u, x, y);
            if (!u->container()) run("burgle_door", world(), u, b->entrance_x(), b->entrance_y());
            if (!u->container()) run("kick_door", world(), u, b);
            if (!u->container()) run("open_door", world(), b->info->number, u->info->number);
        }
        if (u->container()) {
            const auto [x, y] = walkable();
            run("leave_container", world(), u, x, y);
        }
        compute(1);
    }
}
void move_things() {
    Logic* const l = world();
    Things all(l);
    for (int i = 0; i < 30; ++i) {
        Unit* const u = any(all.units);
        if (u->container() || !(u->info->status & status::kAlive)) continue;
        const Place to = walkable();
        run("Map::clear_place", l->map.get(), u);
        run("Map::add_thing", l->map.get(), u);
        run("can_move", l, u, to.x, to.y, i % 8);
        run("can_move", l, u, u->info->x + 1, u->info->y, i % 8);
        run(i % 2 ? "move_thing" : "MoveThing", i % 2 ? l : nullptr, u->info.get(), to.x, to.y, 0, i % 8);
        const Thing* const house = all.buildings.empty() ? nullptr : any(all.buildings);
        if (!house || !u->owner()) continue;
        run(i % 2 ? "enter" : "EnterThing", i % 2 ? l : nullptr, u->info.get(), house->info.get());
        if (u->container()) run(i % 2 ? "leave" : "LeaveThing", i % 2 ? l : nullptr, u->info.get(), to.x, to.y, 0, 3);
        if (u->container()) run("leave", l, u->info.get(), to.x, to.y, 1, 3);
    }
    if (l->map->things) {
        ThingSector* const s = l->map->things.get()->get();
        for (int i = 0; i < 10; ++i) {
            Unit* const u = any(all.units);
            if (u->container()) continue;
            const Place to = walkable();
            run("ThingSector::move", s, u, to.x, to.y);
        }
    }
    for (int i = 0; i < 5; ++i) {
        Unit* const u = any(all.units);
        if (u->container() || !(u->info->status & status::kAlive)) continue;
        run("take_from_map", l, u);
    }
    for (int i = 0; i < 8; ++i) {
        all = Things(l);
        Thing* const t = any(all.all);
        if (t->layer() > 4 && !t->container()) continue;
        run(i % 2 ? "destroy_thing" : "DestroyThing", i % 2 ? l : nullptr, t->info.get());
    }
}
void change_world() {
    Logic* const l = world();
    const Things all(l);
    run("GetThingCount", 0);
    run("GetFrame", 0);
    for (const int32_t i : {0, 1, 29, 30}) run("GetShortPlan", 0, i);
    run("GetLongPlan", 0);
    run("notify::map", l, l->map->strategy.get());
    for (Thing* const t : all.all) if (t->info->number % 9 == 0) for (const int32_t border : {1, 2}) run(border == 1 ? "connect_border" : "ConnectBorderToBaricade", border == 1 ? l : nullptr, t->info->number, border);
    for (int i = 0; i < 4; ++i) {
        const int32_t a = roll(1, 90), b = roll(1, 90);
        run("notify::impact", l, a, b, 0.5f, i);
        run("notify::hit", l, a, b, 0.5f, i);
        run("notify::shot", l, a, b, b, a, i);
        run("notify::countdown", l, 1, a, guest_text("time"));
        run("notify::data", l, a, guest_text("time"));
        run("notify::opponent_task", l, 2, guest_text("abc"));
        run("notify::opponent_objective", l, 2, a, b);
        run("notify::entered", l, all.units[0]->info->number, any(all.all)->info->number);
        run("set_checkmark", l, i, i % 2);
    }
    run("announce_countdown", l);
    run("announce_everything", l, l->listeners.get());
    // A copy of the cells as they come from a file of their own.
    MemoryStream s({}, 1 << 22);
    EXPECT_TRUE(base::save_object(base::kLogic, l->map->strategy.get(), s.stream, 0));
    s.stream->seek(0);
    base::XIIIObject* const copy = base::load_object(base::kLogic, s.stream, nullptr);
    EXPECT_TRUE(copy);
    run("replace_sectors", l, copy);
    run("LogicResize", 0, cells().width + 5, cells().height + 3);
    run("resize_map", l, cells().width - 5, cells().height);
    run("celebrate", l, 1);
}

TEST_P(InLevel, Questions) {
    play([] {
        load_level(GetParam());
        read_map();
        ask_units();
        compute(40);
        ask_units();
    });
}
TEST_P(InLevel, Ways) {
    play([] {
        load_level(GetParam());
        find_ways();
    });
}
TEST_P(InLevel, Units) {
    play([] {
        load_level(GetParam());
        change_units();
        compute(30);
        change_units();
        compute(100);
    });
}
TEST_P(InLevel, Plans) {
    play([] {
        for (const std::string& plan : names_with("make_plan")) {
            load_level(GetParam());
            follow_plans(plan);
            compute(20);
        }
    });
}
TEST_P(InLevel, Orders) {
    play([] {
        load_level(GetParam());
        give_orders();
        compute(100);
    });
}
TEST_P(InLevel, World) {
    play([] {
        load_level(GetParam());
        use_doors();
        compute(20);
        move_things();
        change_world();
        compute(20);
        run(GetParam() % 2 ? "LogicCreate" : "create_map", GetParam() % 2 ? nullptr : world(), 40, 30);
    });
}
INSTANTIATE_TEST_SUITE_P(Levels, InLevel, testing::Range(1, 12));
} // namespace
} // namespace hgn::logic::test
