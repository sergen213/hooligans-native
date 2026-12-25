// Matches between players, and the end of a player's game.
#include "logic/match_setup.h"
#include "base/text.h"
#include "logic/create.h"
#include "logic/map.h"
#include "logic/objects.h"
#include "logic/spawn.h"
#include "logic/world.h"
#include "triggers/score.h"
#include "triggers/town.h"
#include <cmath>

namespace hgn::logic {
namespace {
using triggers::create;
using triggers::insert;
template <class T> T* create_for(int32_t what) { // what: a player, a value of the players, or a limit
    T* const t = allocate<T>();
    t->construct_for(what);
    return t;
}
constexpr int32_t kPolice = 3;
Player* find_or_add(Logic* l, int32_t number) {
    Player* const p = l->player(number);
    return p ? p : add_player(l, number);
}
int32_t number_of_player(int32_t i) { return i < kPolice ? i : i + 1; } // the police is number 3

enum class Match : int32_t { HardCore, Cup, BuildingsLooted, Second, Third, Fourth, Money }; // tMultiPlayerGameType
struct Settings {                                 // the array that the program passes
    int32_t groups, money, minutes, score;
};

void set_up_score(Logic* l, Match match, const Numbers* places, int32_t players) {
    const auto contest = [&](Param p, uint32_t steps) { insert(l, create_for<triggers::ContestScore>(int32_t(p)), steps); };
    switch (match) {
    case Match::HardCore: contest(Param::HardCore, 5); break;
    case Match::Cup:                              // its place comes after those of the players
        create_cup(l, (*places)[2 * players], (*places)[2 * players + 1], base::GuestText("CUPC000-GOLDENCUP0"));
        break;
    case Match::BuildingsLooted: contest(Param(7), 9); break;
    case Match::Second: contest(Param(9), 9); break;
    case Match::Third: contest(Param(8), 9); break;
    case Match::Fourth: contest(Param(12), 9); break;
    case Match::Money: insert(l, create<triggers::StrategicScore>(), 9); break;
    }
}
} // namespace

void spawn_team(Logic* l, int32_t groups, int32_t x, int32_t y, int32_t player) {
    constexpr int32_t kLeader = 10, kKinds[] = {kLeader, 1, 2, 7, 9, 12};
    constexpr const char* kNames[] = {"sniffer", "ruckus", "bricks", "john", "danny", "william", "paul", "vinnie"};
    const int32_t men = groups * int32_t(std::size(kKinds)), side = int32_t(std::ceil(std::sqrt(double(men)))) + 1;
    const int32_t end_x = x + side / 2, end_y = y + side / 2;
    int32_t man = 0;
    for (int32_t cx = end_x - side; cx < end_x && man < men; ++cx)
        for (int32_t cy = end_y - side; cy < end_y && man < men; ++cy) {
            if (!is_open(l->map.get(), cx, cy) || number_at(l->map.get(), cx, cy) != 0) continue;
            const int32_t kind = kKinds[man % 6], group = man / 6;
            if (kind == kLeader) spawn_leader(l, cx, cy, 0, 0, kind, player, kNames[group]);
            else spawn_unit(l, cx, cy, 0, 0, kind, player, group + 1);
            ++man;
        }
}
void set_up_match(Logic* l, int32_t type, int32_t players, const Numbers* values, const Numbers* places) {
    const Settings& s = *reinterpret_cast<const Settings*>(values->begin());
    const Match match = Match(type);
    l->with_goals = false;
    l->players->items.reserve(0, 4);
    if (l->players->items.resize(l->players->size() + 1, 4)) l->players->begin()[l->players->size() - 1] = {};
    for (int32_t i = 1; i <= players; ++i) {
        const int32_t number = number_of_player(i);
        if (!l->player(number)) add_player(l, number);
        insert(l, create_for<triggers::GameOverTrigger>(number), uint32_t(i));
    }
    if (s.minutes > 0) {
        constexpr int32_t kStepsPerMinute = 720;
        insert(l, create<triggers::TimeLimitTrigger>(), uint32_t(s.minutes * kStepsPerMinute));
        const base::GuestText title("countdown");
        for (int32_t i = 1; i <= players; ++i) notify::countdown(l, i, s.minutes * kStepsPerMinute, title); // not to player 4, but to the police
    }
    if (s.score > 0) insert(l, create_for<triggers::ScoreLimitTrigger>(match == Match::Money ? s.score * 1000 : s.score), 10);
    set_up_score(l, match, places, players);
    for (int32_t i = 1; i <= players; ++i) {
        Player* const p = l->player(number_of_player(i));
        if (!p) continue;
        p->set(Param::Money, s.money);
        p->set(Param::Debt, s.money * -50);
        p->set(Param::Outcome, outcome::kOpen);
        spawn_team(l, s.groups, (*places)[2 * i - 2], (*places)[2 * i - 1], p->number);
    }
    insert(l, create<triggers::PubMoneyTrigger>(), 3);
    find_or_add(l, kPolice)->set(Param::Outcome, outcome::kNeutral);
    announce_countdown(l);
}

namespace {
// Borders at the edge of the map, where units can leave it.
void find_exits(const Map* m, const Sectors& sectors, Numbers& exits) {
    const int32_t right = m->strategy->width - 1, bottom = m->strategy->height - 1;
    const auto is_inside = [&](const Vertex* v) { return v->x >= 1 && v->x < right && v->y >= 1 && v->y < bottom; };
    for (int32_t i = 0; const SectorBorder* const b = sectors.border(i); ++i)
        if ((!b->left || !b->right) && !is_inside(sectors.vertex(b->a)) && !is_inside(sectors.vertex(b->b))) exits.append(i);
}
} // namespace
void surrender(Logic* l, int32_t player) {
    constexpr uint32_t kTestSoon = 7;             // steps
    triggers::end_mission(l, player, false, nullptr);
    const Sectors& sectors = static_cast<const Sectors&>(*l->map->strategy->sectors);
    NumberList exits;
    find_exits(l->map.get(), sectors, exits);
    if (exits.count != 0) {
        Plan* const p = make_plan(plans::kRunAway, 0, 0, 2, true); // never given back, as in the original
        for (int32_t i = 0; i < l->things->size(); ++i) {
            Unit* const u = as<Unit>(l->thing(i));
            if (!u || u->owner() != player) continue;
            sectors.border(exits[random().up_to(exits.count - 1)])->middle(&p->target, &p->detail, &sectors);
            u->set_plan(p->copy());
        }
    }
    for (Ptr<EventItem>& list : l->soon)          // the test for his defeat begins anew
        for (EventItem* e = list.get(); e;) {
            EventItem* const next = e->next.get();
            if (auto* const test = base::object_cast<triggers::GameOverTrigger>(e); test && test->player == player) triggers::remove(l, test); // never given back either
            e = next;
        }
    if (Player* const p = l->player(player)) p->set(Param::Outcome, outcome::kLost); // without him the original crashes
    insert(l, create_for<triggers::GameOverTrigger>(player), kTestSoon);
}
void stop_traffic(Logic* l, int32_t direction) {
    constexpr std::string_view kNoise = "AmbientA807"; // the sound of the highway is a thing as well
    constexpr uint32_t kFadesAfter = 200;
    for (int32_t i = 0; i < l->propagators->size(); ++i)
        if (Traffic* const t = as<Traffic>((*l->propagators)[i])) stop_traffic(t, direction);
    if (direction != 1) return;
    for (int32_t i = 1; i < l->things->size(); ++i) {
        const Thing* const t = (*l->things)[i];
        const char* const name = t ? picture_name(l, t->info->picture) : nullptr;
        if (name && std::string_view(name).starts_with(kNoise)) insert(l, create<triggers::HurtEvent>(i, 10.f, 0.f, -1, -1, i), kFadesAfter);
    }
}
void set_param_by_cheat(int32_t player, int32_t which, int32_t value) {
    Logic* const l = world();
    if (Player* const p = l->player(player)) p->set(which, value);
    if (value == 1 || value == 0) triggers::end_mission(l, player, value == 1, nullptr);
}
void announce_result(Logic* l, int32_t player, bool won, const Numbers* params) {
    constexpr int32_t kEnough = 4'000'000;
    if (won) l->running = false;
    if (const Player* const first = l->player(1); l->with_goals && first && first->param(Param::Score) < kEnough) { // the last points
        auto* const score = create<triggers::StrategicScore>();
        score->run(l);
        base::destroy_object(score);
    }
    notify::result(l, player, won, params);
}
} // namespace hgn::logic
