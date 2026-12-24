#include "triggers/victory.h"
#include <algorithm>
#include <cstdio>

namespace hgn::triggers {
namespace {
constexpr int32_t kOpen = logic::outcome::kOpen;
constexpr uint32_t kTestEvery = 24;               // steps: twice a minute of the clock, 2 s

// The best score of the players who are still in the game, and the first player with it. Nobody has more than 0 points: score 0.
struct Best { int32_t score = 0, player = 1; int32_t candidates = 0; };
Best best_player(const Logic* l, int32_t at_least) {
    Best b;
    for (int32_t i = 1; const Player* const p = l->player(i); ++i) {
        if (p->param(Param::Outcome) != kOpen) continue;
        const int32_t score = p->param(Param::Score);
        if (score < at_least) continue;
        ++b.candidates;
        b.score = std::max(b.score, score);
    }
    // Players who are out of the game count here. A fault of the original: one of them can win with the same score.
    while (const Player* const p = l->player(b.player)) {
        if (p->param(Param::Score) == b.score) break;
        ++b.player;
    }
    return b;
}
} // namespace

void ConditionTrigger::construct_every(uint32_t steps) {
    Event::construct();
    begin(this, kTable);
    frequency = steps;
}
void ConditionTrigger::describe(char* text) const { std::sprintf(text, "%3d: base replannable", time); }
void ConditionTrigger::print() const {
    base::debug("ConditionTrigger freq={} ", frequency);
    Event::print();
}
void ConditionTrigger::list_properties() {
    Event::list_properties();
    PropertyList::of_editor().add("freq", frequency);
}
int32_t ConditionTrigger::set_property(int32_t place, const char* text) {
    place = Event::set_property(place, text);
    if (place == 0) frequency = uint32_t(to_number(text));
    return place - 1;
}
bool ConditionTrigger::read_frequency(Stream* s) {
    return read_named(s, "freq:", frequency, 16);
}
bool ConditionTrigger::write_frequency(Stream* s) const { return write_named(s, "freq:", int32_t(frequency)); }

void GameOverTrigger::construct_for(int32_t p) {
    ConditionTrigger::construct_every(kTestEvery);
    begin(this, kTable);
    lost_message = goal = 0;
    player = p;
}
void GameOverTrigger::win(Logic* l, int32_t message) {
    if (message) show_message(l, message);
    logic::set_checkmark(l, goal, true);
    end_mission(l, player, true, this);
    stop();
}
void GameOverTrigger::lose(Logic* l, int32_t message) {
    if (message) show_message(l, message);
    end_mission(l, player, false, this);
    stop();
}
void GameOverTrigger::execute(Logic* l) {
    const Player* const p = l->player(player);
    if (p && p->param(Param::HardCore) == 0) lose(l, player == kHuman ? lost_message : 0);
}
void GameOverTrigger::describe(char* text) const { std::sprintf(text, "%3d: game over", time); }
void GameOverTrigger::print() const {
    base::debug("GameOverTrigger ");
    ConditionTrigger::print();
}
void GameOverTrigger::list_properties() {
    ConditionTrigger::list_properties();
    PropertyList list = PropertyList::of_editor();
    list.add("pid", player);
    list.add("loose msg", lost_message);
    list.add("win vinkje", goal);
}
int32_t GameOverTrigger::set_property(int32_t place, const char* text) {
    place = ConditionTrigger::set_property(place, text);
    if (place == 0) player = to_number(text);
    else if (place == 1) lost_message = to_number(text);
    else if (place == 2) goal = to_number(text);
    return place - 3;
}

void BusLeavesTrigger::construct() {
    GameOverTrigger::construct();
    begin(this, kTable);
    bus = {};
}
// The original looks at the old value of the member here, not at the new one, and complains by chance.
void BusLeavesTrigger::construct_for_bus(Car* b) {
    GameOverTrigger::construct();
    begin(this, kTable);
    if (!bus) base::debug("GameOverLevel2Trigger constructor: no bus!!!\n");
    bus.value = guest::to_guest(b);
    player = kHuman;
}
void BusLeavesTrigger::execute(Logic* l) {
    constexpr int32_t kDestroyed = 13, kAway = 14; // messages
    constexpr int32_t kEdge = 41;                  // the bus is gone when it drives up beyond this line
    if (!bus) {
        base::debug("GameOverLevel2Trigger::Execute() not properly initialized\n");
        return;
    }
    const logic::ThingInfo& info = *bus->thing.info;
    if (!(info.status & logic::status::kAlive)) return lose(l, kDestroyed);
    if ((info.direction & 7) == 1 && info.y < kEdge) {
        show_message(l, kAway);
        logic::set_checkmark(l, goal, true);
        end_mission_later(l, player, true, 60, this);
        stop();
        return;
    }
    GameOverTrigger::execute(l);
}
void BusLeavesTrigger::describe(char* text) const { std::sprintf(text, "%3d: game over lvl 2", time); }
void BusLeavesTrigger::print() const {
    base::debug("GameOverLevel2Trigger ");
    GameOverTrigger::print();
}
void BusLeavesTrigger::after_load() {
    if (bus) bus.value = guest::to_guest(find_car(logic::world(), int32_t(bus.value)));
}
bool BusLeavesTrigger::read_bus(Stream* s) {
    const port::Temporary<int32_t> number;
    if (!s->read_integer(&*number)) return false;
    if (*number) bus.value = addr(*number);
    return true;
}
bool BusLeavesTrigger::write_bus(Stream* s) const { return s->write_integer(uint32_t(bus ? bus->number() : 0)); }

void OpponentsBeatenTrigger::construct() {
    GameOverTrigger::construct();
    begin(this, kTable);
}
void OpponentsBeatenTrigger::execute(Logic* l) {
    constexpr int32_t kLeaders = 4, kPrison = -6;  // x of people whom the police took away
    constexpr int32_t kArrested = 9, kAllBeaten = 7;
    const Player* const opponents = l->player(kOpponents);
    if (!opponents) return;                        // the original crashes
    for (int32_t i = 1; i <= kLeaders; ++i) {
        const int32_t number = opponents->leader_number(i);
        const Unit* const boss = number ? find_unit(l, number) : nullptr;
        if (boss && !is_alive(boss) && boss->info->x == kPrison) lose(l, kArrested);
    }
    if (opponents->param(Param::HardCore) < 1 && opponents->param(Param::LeaderPlaces) == kLeaders) win(l, kAllBeaten);
}
void OpponentsBeatenTrigger::describe(char* text) const { std::sprintf(text, "%3d: game over lvl8", time); }

void SurviveTrigger::construct() {
    GameOverTrigger::construct();
    begin(this, kTable);
    until = men = leaders = won_message = 0;
}
void SurviveTrigger::execute(Logic* l) {
    const Player* const p = l->player(player);
    if (!p) return;                               // the original crashes
    if (p->param(Param::LeaderPlaces) < leaders || p->param(Param::HardCore) < men) return lose(l, lost_message);
    if (l->time > uint32_t(until)) win(l, won_message);
}
void SurviveTrigger::describe(char* text) const { std::sprintf(text, "%3d: game over: survive", time); }
char* SurviveTrigger::title(char* text) const { return std::strcpy(text, "Survive..."); }
void SurviveTrigger::print() const {
    base::debug("GameOverTriggerSurvive ");
    GameOverTrigger::print();
}
void SurviveTrigger::list_properties() {
    GameOverTrigger::list_properties();
    PropertyList list = PropertyList::of_editor();
    for (const char* const name : {"leader#", "unit#", "period", "win msg"}) list.add_name(name);
    for (const int32_t value : {leaders, men, until, won_message}) list.add_value(value);
}
int32_t SurviveTrigger::set_property(int32_t place, const char* text) {
    place = GameOverTrigger::set_property(place, text);
    switch (place) {
    case 0: leaders = to_number(text); break;
    case 1: men = to_number(text); break;
    case 2: until = to_number(text); break;
    case 3: won_message = to_number(text); break;
    }
    return place - 4;
}

void MenInsideTrigger::construct() {
    GameOverTrigger::construct();
    begin(this, kTable);
    container = men = leaders = won_message = 0;
}
// A leader is a hard-core man as well and counts for both numbers, so one man less than the goal says is enough.
void MenInsideTrigger::execute(Logic* l) {
    ContainerThing* const c = find_container(l, container);
    if (!c) {
        base::debug("GameOverTriggerUnitsInContainer::Execute() -> error containerID ({})!\n", uint32_t(container));
        return;
    }
    int32_t leaders_inside = 0, men_inside = 0;
    for (int32_t i = 0; Thing* const t = person_in(c, i); ++i) {
        if (t->owner() != player) continue;
        leaders_inside += logic::cast(t, logic::Class::Leader) != nullptr;
        men_inside += logic::cast(t, logic::Class::HardCore) != nullptr;
    }
    if (leaders_inside >= leaders && men_inside >= men) win(l, won_message);
}
void MenInsideTrigger::describe(char* text) const { std::sprintf(text, "%3d: game over: unit in cont", time); }
void MenInsideTrigger::print() const {
    base::debug("GameOverTriggerUnitsInContainer ");
    GameOverTrigger::print();
}
void MenInsideTrigger::list_properties() {
    GameOverTrigger::list_properties();
    PropertyList list = PropertyList::of_editor();
    list.add("container", container);
    list.add("#leaders", leaders);
    list.add("#units", men);
    list.add("win msg", won_message);
}
int32_t MenInsideTrigger::set_property(int32_t place, const char* text) {
    place = GameOverTrigger::set_property(place, text);
    switch (place) {
    case 0: container = to_number(text); break;
    case 1: leaders = to_number(text); break;
    case 2: men = to_number(text); break;
    case 3: won_message = to_number(text); break;
    }
    return place - 4;
}

void TimeLimitTrigger::construct() {
    ConditionTrigger::construct();
    begin(this, kTable);
}
void TimeLimitTrigger::execute(Logic* l) {
    end_mission(l, best_player(l, INT32_MIN).player, true, this);
    stop();
}
void TimeLimitTrigger::describe(char* text) const { std::sprintf(text, "%3d: game over time limit", time); }
char* TimeLimitTrigger::title(char* text) const { return std::strcpy(text, "time limit"); }

void ScoreLimitTrigger::construct_for(int32_t points) {
    ConditionTrigger::construct();
    begin(this, kTable);
    limit = points;
}
void ScoreLimitTrigger::execute(Logic* l) {
    const Best best = best_player(l, limit);
    if (!best.candidates) return;
    end_mission(l, best.player, true, this);
    stop();
}
void ScoreLimitTrigger::describe(char* text) const { std::sprintf(text, "%3d: game over score limit", time); }
void ScoreLimitTrigger::list_properties() { PropertyList::of_editor().add("score limit", limit); } // without time and frequency
int32_t ScoreLimitTrigger::set_property(int32_t place, const char* text) {
    if (place == 0) limit = to_number(text);
    return place - 1;
}
} // namespace hgn::triggers
