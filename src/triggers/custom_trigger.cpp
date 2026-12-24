#include "triggers/custom_trigger.h"
#include "triggers/actions.h"
#include "triggers/conditions.h"
#include "triggers/spawn_actions.h"
#include <cstdio>

namespace hgn::triggers {
void CustomTrigger::construct() {
    ConditionTrigger::construct();
    begin(this, kTable);
    id = 0;
    enabled = 1;
    message = 0;
    conditions.value = guest::to_guest(create_list());
    actions.value = guest::to_guest(create_list());
}
void CustomTrigger::on_free() {
    base::destroy_object(conditions.get());
    base::destroy_object(actions.get());
}
void CustomTrigger::enable(bool on) { enabled = on ? enabled | 1 : enabled & ~1u; }
void CustomTrigger::execute(Logic* l) {
    if (!(enabled & 1)) return;
    for (int32_t i = 0; i < conditions->size(); ++i)
        if (auto* const c = static_cast<Condition*>((*conditions)[i]); c && !c->test(l)) return;
    if (!(enabled & 2)) stop();
    if (message) show_message(l, message);
    for (int32_t i = 0; i < actions->size(); ++i)
        if (auto* const a = static_cast<Action*>((*actions)[i])) a->run(l, this);
}
void CustomTrigger::describe(char* text) const {
    if (id) std::sprintf(text, "%3d: custom trigger %d", time, id);
    else std::sprintf(text, "%3d: custom trigger", time);
}
char* CustomTrigger::title(char* text) const {
    *text = 0;
    for (int32_t i = 0; i < actions->size() && !*text; ++i)
        if (auto* const a = static_cast<Action*>((*actions)[i])) a->title_to(text); // the original crashes when there is none
    return text;
}

namespace {
void list_parts(PropertyList& out, const char* title, const ObjectList& parts) {
    const int32_t n = parts.size();
    out.add(title, n);
    for (int32_t i = 0; i < n; ++i) {
        auto* const part = static_cast<Editable*>(parts[i]);
        char name[32];
        std::snprintf(name, sizeof name, " %d: type:", i);
        if (!part) {
            out.add(name, "n (type name)");
            continue;
        }
        out.add_name(name);
        const LocalText description;
        part->describe_to(description.get());
        out.add_value(description.get());
        part->list(out);
    }
}
// Sets the value at this place in a list of parts. Place 0 of every part is its type: a name there makes a new part.
template <auto Make> int32_t set_in_parts(ObjectList& parts, int32_t place, const char* text) {
    const int32_t n = parts.size();
    for (int32_t i = 0; i < n; ++i) {
        auto* const part = static_cast<Editable*>(parts[i]);
        if (place == 0) {
            base::destroy_object(part);
            parts.begin()[i].value = guest::to_guest(Make(text));
            return -1;
        }
        --place;
        if (part && (place = part->set(place, text)) < 0) return -1;
    }
    return place;
}
} // namespace
void CustomTrigger::list_properties() {
    ConditionTrigger::list_properties();
    PropertyList list = PropertyList::of_editor();
    list.add("trigerid", id);
    list.add("enable#", int32_t(enabled));
    list.add("int msg", message);
    list_parts(list, "#conditions", *conditions);
    list_parts(list, "#actions", *actions);
}
int32_t CustomTrigger::set_property(int32_t place, const char* text) {
    place = ConditionTrigger::set_property(place, text);
    if (place < 0) return place;
    switch (place) {
    case 0: id = to_number(text); return -1;
    case 1: enabled = uint32_t(to_number(text)); return -1;
    case 2: message = to_number(text); return -1;
    case 3: conditions->items.reserve(to_number(text), 4); return -1;
    }
    place = set_in_parts<make_condition>(*conditions, place - 4, text);
    if (place < 0) return -1;
    if (place == 0) {
        actions->items.reserve(to_number(text), 4);
        return -1;
    }
    return set_in_parts<make_action>(*actions, place - 1, text);
}

namespace {
template <class Part> struct Kind { const char* name; size_t letters; Part* (*make)(); };
template <class Part, class T> Part* make() { return create<T>(); }
template <class Part, size_t N> Part* make_by_name(const Kind<Part> (&kinds)[N], const char* name) {
    if (!name) return nullptr;
    for (const Kind<Part>& k : kinds)
        if (std::strncmp(name, k.name, k.letters) == 0) return k.make();
    return nullptr;
}
} // namespace
Condition* make_condition(const char* name) {
    static constexpr Kind<Condition> kKinds[] = {
        {"alive", 1, make<Condition, AliveCondition>},
        {"bank robber", 2, make<Condition, LootCarrierCondition>},
        {"building trashed", 2, make<Condition, BuildingLootedCondition>},
        {"cup owner", 1, make<Condition, CupOwnerCondition>},
        {"dead", 1, make<Condition, DeadCondition>},
        {"fighting", 1, make<Condition, FightingCondition>},
        {"in building", 4, make<Condition, InBuildingCondition>},
        {"in sector", 4, make<Condition, InSectorCondition>},
        {"param", 1, make<Condition, PlayerParamCondition>},
        {"team in sector", 2, make<Condition, TeamInSectorCondition>},
        {"thing status", 2, make<Condition, ThingCondition>},
        {"whole team in sector", 1, make<Condition, WholeTeamInSectorCondition>},
    };
    return make_by_name(kKinds, name);
}
Action* make_action(const char* name) {
    static constexpr Kind<Action> kKinds[] = {
        {"available", 1, make<Action, OfferUnitsAction>},
        {"bot task", 1, make<Action, BotTaskAction>},
        {"command", 1, make<Action, CommandAction>},
        {"disable", 1, make<Action, DisableAction>},
        {"enable", 1, make<Action, EnableAction>},
        {"fixedidspawn", 1, make<Action, SpawnWithOrdersAction>},
        {"insertplan", 1, make<Action, InsertEventAction>},
        {"lvl5 vehicle spawn", 4, make<Action, PlayerBusAction>},
        {"lvl7 ticketman spawn", 4, make<Action, TicketManAction>},
        {"make obj", 1, make<Action, MakeThingAction>},
        {"ov", 2, make<Action, GoalAction>},
        {"objective", 1, make<Action, BotObjectiveAction>},
        {"passableborder", 1, make<Action, BorderAction>},
        {"spawn", 2, make<Action, SpawnAction>},
        {"stop traffic", 2, make<Action, StopTrafficAction>},
        {"setbankloot", 4, make<Action, GiveLootAction>},
        {"set player param", 5, make<Action, PlayerParamAction>},
        {"set trigger property", 5, make<Action, TriggerPropertyAction>},
        {"tram", 4, make<Action, TramAction>},
        {"train", 4, make<Action, TrainAction>},
        {"victory", 2, make<Action, VictoryAction>},
        {"vehicle spawn", 2, make<Action, VehicleAction>},
    };
    return make_by_name(kKinds, name);
}
} // namespace hgn::triggers
