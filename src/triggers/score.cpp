#include "triggers/score.h"
#include <cstdio>

namespace hgn::triggers {
namespace {
// Points for one of each value of a player.
constexpr int32_t kPoints[] = {50, 0, 0, 0, 0, 0, 0, 0, 0, 50, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 50000, 50000, 50000, 75000, 100000, 150000, 150000, 150000, 1, 0};
void score_players(Logic* l) {
    for (int32_t i = 1; Player* const p = l->player(i); ++i) {
        uint32_t score = 0;
        int32_t param = 1;
        for (const int32_t points : kPoints) score += uint32_t(p->param(param++)) * uint32_t(points);
        p->set(Param::Score, int32_t(score));
    }
}
} // namespace

void StrategicScore::construct() {
    ConditionTrigger::construct();
    begin(this, kTable);
}
void StrategicScore::execute(Logic* l) { score_players(l); }
void StrategicScore::describe(char* text) const { std::sprintf(text, "%3d: strategic score trigger", time); }

void ContestScore::construct_for(int32_t p) {
    ConditionTrigger::construct();
    begin(this, kTable);
    param = p;
}
void ContestScore::execute(Logic* l) {
    if (param == 0) return;
    for (int32_t i = 1; Player* const p = l->player(i); ++i) p->set(Param::Score, p->param(param));
}
const char* ContestScore::name() const {
    switch (param) {
    case 1: return "ParamMoney";
    case 2: return "ParamFrags";
    case 7: return "ParamBeerDrunk";
    case 8: return "ParamDopeUsed";
    case 9: return "ParamWhoresFucked";
    case 13: return "ParamScore";
    default: return "???";
    }
}
void ContestScore::describe(char* text) const { std::sprintf(text, "%3d: contest(%s)", time, name()); }
void ContestScore::list_properties() { PropertyList::of_editor().add("param", name()); }

void TargetScore::construct() {
    ConditionTrigger::construct();
    begin(this, kTable);
    logic::initialize(targets);
}
void TargetScore::on_delete() {
    targets.clear();
    end_base(this);
}
void TargetScore::execute(Logic* l) {
    constexpr int32_t kForTarget = 1'000'000;
    score_players(l);
    Player* const human = l->player(kHuman);
    if (!human) return;
    for (int32_t i = 0; i < targets.count; ++i)
        if (const ContainerThing* const b = find_building(l, targets[i]); b && has(b, status::kWrecked)) human->add(Param::Score, kForTarget);
}
void TargetScore::describe(char* text) const { std::sprintf(text, "%3d: lvl4 score", time); }
void TargetScore::list_properties() {
    ConditionTrigger::list_properties();
    PropertyList::of_editor().add("targets#", targets, " tgt[%d]");
}

void StadiumScore::construct() {
    ConditionTrigger::construct();
    begin(this, kTable);
    logic::initialize(stadiums);
}
void StadiumScore::on_delete() {
    stadiums.clear();
    end_base(this);
}
void StadiumScore::execute(Logic* l) {
    constexpr int32_t kSupporter = int32_t(UnitKind::Supporter);
    int32_t men[3] = {};
    for (int32_t s = 0; s < stadiums.count; ++s) {
        ContainerThing* const stadium = find_container(l, stadiums[s]);
        for (int32_t i = 0; stadium && i < people_in(stadium); ++i) {
            Unit* const u = logic::as<Unit>(person_in(stadium, i));
            if (!u) continue;
            if (!has(u, status::kCounted)) {      // from now on he belongs to the stadium and not to his player
                u->info->status |= status::kCounted;
                if (Player* const p = u->owner() ? l->player(u->owner()) : nullptr) port::virtual_call<void>(p, 58, 0, static_cast<Thing*>(u));
            }
            if (u->info->picture == kSupporter) continue;
            const int32_t owner = u->owner();
            if (owner == kHuman || owner == kOpponents) ++men[owner];
        }
    }
    for (const int32_t i : {kHuman, kOpponents})
        if (Player* const p = l->player(i)) p->set(Param::Score, men[i]);
}
void StadiumScore::describe(char* text) const { std::sprintf(text, "%3d: lvl10 score", time); }
void StadiumScore::list_properties() {
    ConditionTrigger::list_properties();
    PropertyList::of_editor().add("stadions", stadiums, " std[%d]");
}
int32_t StadiumScore::set_property(int32_t place, const char* text) {
    place = ConditionTrigger::set_property(place, text);
    if (place == 0) {
        stadiums.set_count(to_number(text));
        return -1;
    }
    --place;
    if (place >= 0 && place < stadiums.count) stadiums[place] = to_number(text);
    return place - stadiums.count;
}
} // namespace hgn::triggers
