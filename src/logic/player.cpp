#include "logic/player.h"
#include "logic/classes.h"
#include "logic/orders.h"
#include "logic/units.h"
#include "logic/world.h"

namespace hgn::logic {
namespace {
constexpr int32_t kParams = int32_t(Param::Count);

Ptr<Numbers> make_numbers() {
    Numbers* const n = allocate<Numbers>();
    initialize(*n);
    return {guest::to_guest(n)};
}
void give_back(Ptr<Numbers> n) {
    if (!n) return;
    n->clear();
    guest::free(n.value);
}
// Statistics of the hard-core men by kind; leaders are counted apart.
Param param_of(int32_t kind) {
    switch (UnitKind(kind)) {
    case UnitKind::Rat: return Param::Rats;
    case UnitKind::Raver: return Param::Ravers;
    case UnitKind::Biker: return Param::Bikers;
    case UnitKind::Bulch: return Param::Bulches;
    case UnitKind::Chick: return Param::Chicks;
    case UnitKind::Suit: return Param::Suits;
    case UnitKind::Hooligan: return Param::Hooligans;
    default: return Param::Count;
    }
}
void add_to_selection(Player* p, int32_t unit) {
    int32_t place = 0;
    if (p->selection->find(unit, place)) return;
    p->selection->insert(place, unit);
    notify::selected(world(), p->number, unit, true);
}
Leader* leader_at(const Player* p, int32_t place) { return place >= 1 && place <= p->leader_places() ? p->leaders[place].get() : nullptr; }
void select_men(Player* p, int32_t which) {
    if (which == kWholeTeam) {
        for (int32_t i = world()->thing_count; i >= 0; --i)
            if (HardCore* const man = as<HardCore>(world()->thing(i)); man && reinterpret_cast<Unit*>(man)->owner() == p->number) p->select(i);
        return;
    }
    Leader* const l = leader_at(p, which);
    if (!l || !(l->info->status & status::kAlive)) return;
    add_to_selection(p, l->info->number);
    for (int32_t i = 0; i < l->leader().group_size; ++i) add_to_selection(p, l->leader().group[i]);
}
} // namespace

// ---- parameters -----------------------------------------------------------------------------------------
int32_t* Player::values(int32_t at_least) {
    if (params->count < at_least) params->set_count(at_least);
    return params->begin();
}
void Player::changed(int32_t which) { notify::param(world(), number, which, (*params)[which]); }
// Fault of the original: a parameter just behind the end is read as well.
int32_t Player::param(int32_t which) const { return params->count < which ? 0 : (*params)[which]; }
void Player::add(int32_t which, int32_t change) {
    if (change == 0) return;
    values(which + 1)[which] += change;
    changed(which);
}
void Player::set(int32_t which, int32_t value) {
    int32_t& v = values(which + 1)[which];
    if (v == value) return;
    v = value;
    changed(which);
}
void Player::pay(int32_t change) {
    add(Param::Money, change);
    if (change < 0) add(Param::MoneySpent, -change);
}
int32_t Player::money() const { return params->count < 1 ? 0 : (*params)[int32_t(Param::Money)]; }
int32_t Player::leader_places() const { return params->count < int32_t(Param::LeaderPlaces) ? 0 : (*params)[int32_t(Param::LeaderPlaces)]; }
int32_t Player::leader_number(int32_t place) const {
    const Leader* const l = leader_at(this, place);
    return l ? l->info->number : 0;
}
int32_t money(const Player* p) { return p->money(); }

// ---- selection ------------------------------------------------------------------------------------------
void Player::clear_selection() {
    for (int32_t i = 0; i < selection->count; ++i) notify::selected(world(), number, (*selection)[i], false);
    selection->clear();
}
void Player::select(int32_t unit) {
    Unit* const u = static_cast<Unit*>(world()->thing(unit));
    if (u && u->is_combatant() && u->owner() == number && (u->info->status & status::kAlive)) add_to_selection(this, unit);
}
void Player::select_only(int32_t unit) {
    clear_selection();
    if (unit != 0) select(unit);
}
void Player::deselect(int32_t unit) {
    int32_t place = 0;
    if (!selection->find(unit, place)) return;
    notify::selected(world(), number, unit, false);
    selection->erase(place);
}
Unit* Player::selected(int32_t i) const { return i < selection->count ? as<Unit>(world()->thing((*selection)[i])) : nullptr; }

void select_group(Player* p, int32_t which) { select_men(p, which); }
void select_only_group(Player* p, int32_t which) {
    p->clear_selection();
    select_men(p, which);
}
void deselect_group(Player* p, int32_t which) {
    if (which == kWholeTeam) {
        p->clear_selection();
        return;
    }
    Leader* const l = leader_at(p, which);
    if (!l) return;
    add_to_selection(p, l->info->number);         // the original does so for an unselected leader
    for (int32_t i = 0; i < l->leader().group_size; ++i) p->deselect(l->leader().group[i]);
    p->deselect(l->info->number);
}
namespace {
// Fault of the original: it reads next to the array when the place is wrong.
int32_t officer_at(const PolicePlayer* p, int32_t place, bool& wrong) {
    wrong = place > p->officers->count || place < 1;
    return wrong ? 0 : (*p->officers)[place - 1];
}
} // namespace
void select_officer(PolicePlayer* p, int32_t place) {
    bool wrong;
    if (const int32_t n = officer_at(p, place, wrong); !wrong) p->select(n);
}
void select_only_officer(PolicePlayer* p, int32_t place) {
    bool wrong;
    if (const int32_t n = officer_at(p, place, wrong); !wrong) p->select_only(n);
}
void deselect_officer(PolicePlayer* p, int32_t place) {
    bool wrong;
    if (const int32_t n = officer_at(p, place, wrong); !wrong) p->deselect(n);
}

// ---- units ----------------------------------------------------------------------------------------------
void count_unit(Player* p, bool joins, Unit* u) {
    if (!u) return;
    if (!joins) p->deselect(u->info->number);
    const auto count = [&](Param which) {
        if (joins) p->add(which, 1);
        else if (p->param(which) > 0) p->add(which, -1);
    };
    count(Param::Men);
    if (!as<HardCore>(u)) return;
    count(Param::HardCore);
    if (Leader* const l = as<Leader>(u)) {
        if (!joins) p->add(Param::Leaders, -1);
        else if (p->param(Param::LeaderPlaces) < 10) { // the place of a dead leader stays taken
            p->add(Param::Leaders, 1);
            p->add(Param::LeaderPlaces, 1);
            const int32_t place = p->param(Param::LeaderPlaces);
            l->leader().group_id = uint8_t(place);
            p->leaders[place] = {guest::to_guest(l)};
        }
        return;
    }
    if (const Param which = param_of(u->info->picture); which != Param::Count) p->add(which, joins ? 1 : -1);
    if (joins) return;
    // Fault of the original: the men of the newest leader keep their number in his group.
    for (int32_t place = 1; place < p->param(Param::LeaderPlaces); ++place)
        if (Leader* const l = p->leaders[place].get()) l->forget(u);
}
void count_officer(PolicePlayer* p, bool joins, Unit* u) {
    count_unit(p, joins, u);
    Police* const officer = joins ? as<Police>(u) : nullptr;
    if (officer && !is_riot_squad(officer)) p->officers->append(u->info->number);
}
void follow(Player* p, Unit* u, int32_t place) {
    if (Leader* const l = leader_at(p, place)) l->adopt(u);
}
void command(Player* p, Order* o) {
    for (int32_t i = 0; i < p->selection->count; ++i)
        if (Unit* const u = p->selected(i)) u->set_plan(o->make_plan());
}
void command_later(Player* p, Order* o) {
    for (int32_t i = 0; i < p->selection->count; ++i)
        if (Unit* const u = p->selected(i)) add_plan(u, o->make_plan());
}
void give_up(Player* p) { surrender(world(), p->number); }

// ---- beginning and end ----------------------------------------------------------------------------------
Player* construct(Player* p) {
    base::construct_xiii_node(base::kLogic, p);
    p->table = table(Table::Player);
    p->reserved_28 = 0;
    p->number = 0;
    p->old_money = 0;
    p->selection = make_numbers();
    p->params = make_numbers();
    p->params->set_count(kParams);
    return p;
}
PolicePlayer* construct(PolicePlayer* p) {
    construct(static_cast<Player*>(p));
    p->table = table(Table::PlayerPolice);
    p->officers = make_numbers();
    return p;
}
Player* make_player() { return construct(allocate<Player>()); }
PolicePlayer* make_police_player() { return construct(allocate<PolicePlayer>()); }

bool start(Player* p, int32_t number) {
    p->number = number;
    p->add(Param::Money, 1000);
    p->set(Param::Outcome, outcome::kOpen);
    return true;
}
bool start_police(PolicePlayer* p, int32_t number) {
    start(p, number);
    p->set(Param::Outcome, outcome::kNeutral);
    return true;
}
void end(Player* p) {                             // the pointers stay behind
    p->reserved_28 = 0;
    give_back(p->selection);
    give_back(p->params);
}
bool after_loading(Player* p, void*) {
    if (p->params->count < kParams) p->params->set_count(kParams);
    int32_t* const v = p->params->begin();
    v[int32_t(Param::Money)] += p->old_money;
    p->old_money = 0;
    // The units are counted again when the simulation takes them over.
    v[12] = 0;                                    // pubs
    for (Param which : {Param::LeaderPlaces, Param::Leaders, Param::Men, Param::HardCore, Param::Rats, Param::Ravers, Param::Bikers, Param::Bulches, Param::Chicks, Param::Suits, Param::Hooligans})
        v[int32_t(which)] = 0;
    p->selection->clear();
    return true;
}
bool after_loading_police(PolicePlayer* p, void* stream) {
    after_loading(p, stream);
    (*p->params)[int32_t(Param::Outcome)] = outcome::kNeutral;
    return true;
}
void announce(Player* p) {
    for (int32_t i = 0; i < p->selection->count; ++i) notify::selected(world(), p->number, (*p->selection)[i], false);
    for (int32_t i = 0; i < p->selection->count; ++i) notify::selected(world(), p->number, (*p->selection)[i], true);
    for (int32_t i = 1; i < p->params->count; ++i) notify::param(world(), p->number, i, (*p->params)[i]);
}
void copy(Player* to, const Player* from) {
    to->number = from->number;
    for (int32_t i = 0; i < from->selection->count; ++i) to->selection->append((*from->selection)[i]);
    to->old_money = from->old_money;
    for (int32_t i = 0; i < from->params->count; ++i) to->params->append((*from->params)[i]);
}
} // namespace hgn::logic
