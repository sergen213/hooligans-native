#include "triggers/actions.h"
#include "triggers/arrivals.h"
#include <cstdio>

namespace hgn::triggers {
void BotObjectiveAction::construct() {
    begin(this, kTable);
    objective = param = 0;
    value = {};
}
void BotObjectiveAction::execute(Logic* l, CustomTrigger*) { logic::notify::opponent_objective(l, objective, param, int32_t(value.value)); }
void BotObjectiveAction::list_properties(base::Array* names, base::Array* values) const {
    PropertyList list(names, values);
    list.add("  obj", objective);
    list.add("  param#", param);
    list.add("  value", value);
}
int32_t BotObjectiveAction::set_property(int32_t place, const char* text) { // of TriggerPropertyAction as well
    if (place == 0) objective = to_number(text);
    else if (place == 1) param = to_number(text);
    else if (place == 2) replace_text(value, text);
    return place - 3;
}

void BotTaskAction::construct() {
    begin(this, kTable);
    player = 0;
    value = {};
}
void BotTaskAction::execute(Logic* l, CustomTrigger*) { logic::notify::opponent_task(l, player, value.get()); }
void BotTaskAction::list_properties(base::Array* names, base::Array* values) const {
    PropertyList list(names, values);
    list.add("  player", player);
    list.add("  value", value);
}
int32_t BotTaskAction::set_property(int32_t place, const char* text) {
    if (place == 0) player = to_number(text);
    else if (place == 1) replace_text(value, text);
    return place - 2;
}

void DisableAction::construct() {
    begin(this, kTable);
    id = 0;
}
void DisableAction::switch_trigger(Logic* l, CustomTrigger* self, bool on) const {
    CustomTrigger* const t = id ? static_cast<CustomTrigger*>(find_trigger(l, id)) : self;
    if (t) t->enable(on);
}
void DisableAction::execute(Logic* l, CustomTrigger* self) { switch_trigger(l, self, false); }
void DisableAction::list_properties(base::Array* names, base::Array* values) const { PropertyList(names, values).add("  id", id); }
int32_t DisableAction::set_property(int32_t place, const char* text) {
    if (place == 0) id = to_number(text);
    return place - 1;
}
void EnableAction::construct() {
    begin(this, kTable);
    id = 0;
}
void EnableAction::execute(Logic* l, CustomTrigger* self) { switch_trigger(l, self, true); }

void TriggerPropertyAction::construct() {
    begin(this, kTable);
    id = place = 0;
    value = {};
}
void TriggerPropertyAction::execute(Logic* l, CustomTrigger*) {
    if (Object* const t = find_trigger(l, id)) port::virtual_call<int32_t>(t, slot::SetProperty, place, value.get());
}
void TriggerPropertyAction::list_properties(base::Array* names, base::Array* values) const {
    PropertyList list(names, values);
    list.add("  triggerID", id);
    list.add("  index", place);
    list.add("  value", value);
}

void OfferUnitsAction::construct() {
    begin(this, kTable);
    logic::initialize(units);
    pub = 0;
}
void OfferUnitsAction::on_delete() {
    units.clear();
    end_base(this);
}
void OfferUnitsAction::execute(Logic* l, CustomTrigger*) {
    ContainerThing* const p = find_pub(l, pub);
    if (!p) return;
    for (int32_t i = 0; i < units.count; ++i) offer_in_pub(p, UnitKind(units[i]));
}
void OfferUnitsAction::list_properties(base::Array* names, base::Array* values) const {
    PropertyList list(names, values);
    list.add("  pub id", pub);
    list.add("  unit types", units, "   %d");
}
int32_t OfferUnitsAction::set_property(int32_t place, const char* text) {
    if (place == 0) pub = to_number(text);
    else if (place == 1) units.set_count(to_number(text));
    place -= 2;
    if (place >= 0 && place < units.count) units[place] = to_number(text);
    return place - units.count;
}

void InsertEventAction::construct() {
    begin(this, kTable);
    delay = 0;
    event = {};
}
// The event stays in this member as well, although the plan deletes it later; the trigger must not run twice.
void InsertEventAction::execute(Logic* l, CustomTrigger*) {
    if (event) insert(l, event.get(), uint32_t(delay));
}
void InsertEventAction::list_properties(base::Array* names, base::Array* values) {
    PropertyList list(names, values);
    list.add("  delay", delay);
    if (!event) {
        list.add("  plan", "n (b,c)");
        return;
    }
    list.add_name("  plan");
    const LocalText description;
    port::virtual_call<void>(event.get(), slot::Describe, description.get());
    list.add_value(description.get());
    port::virtual_call<void>(event.get(), 37);    // its own values, always for the lists of the editor
}
Event* event_from_text(const char* text) {
    switch (text ? *text : 0) {
    case 'b': return create<PlayerBusTrigger>();
    case 'c': return create<CustomTrigger>();
    default: return nullptr;
    }
}
int32_t InsertEventAction::set_property(int32_t place, const char* text) {
    if (place == 0) delay = to_number(text);
    else if (place == 1) {
        base::destroy_object(event.get());
        event.value = guest::to_guest(event_from_text(text));
        return -1;
    }
    place -= 2;
    return event ? port::virtual_call<int32_t>(event.get(), slot::SetProperty, place, text) : place;
}

void MakeThingAction::construct() {
    begin(this, kTable);
    name = {};
    x = y = direction = owner = 0;
}
void MakeThingAction::execute(Logic* l, CustomTrigger*) {
    if (name) make_thing(l, name.get(), x, y, direction, owner);
}
void MakeThingAction::describe(char* text) const {
    if (name) std::sprintf(text, "make %s", name.get());
    else std::strcpy(text, "make obj");
}
void MakeThingAction::list_properties(base::Array* names, base::Array* values) const {
    PropertyList list(names, values);
    list.add("  x", x);
    list.add("  y", y);
    list.add("  ori", direction);
    list.add("  owner", owner);
    list.add("  name", name);
}
int32_t MakeThingAction::set_property(int32_t place, const char* text) {
    switch (place) {
    case 0: x = to_number(text); break;
    case 1: y = to_number(text); break;
    case 2: direction = to_number(text); break;
    case 3: owner = to_number(text); break;
    case 4: replace_text(name, text); break;
    }
    return place - 5;
}

void VictoryAction::construct() {
    begin(this, kTable);
    player = 0;
    won = true;
}
void VictoryAction::execute(Logic* l, CustomTrigger* self) {
    end_mission(l, player, won, self);
    self->stop();
}
void VictoryAction::describe(char* text) const { std::sprintf(text, "victory %d %s", player, won ? "win" : "loose"); }
void VictoryAction::list_properties(base::Array* names, base::Array* values) const {
    PropertyList list(names, values);
    list.add("  team", player);
    list.add("  victory", won);
}

void BorderAction::construct() {
    begin(this, kTable);
    border = 0;
    passable = true;
}
void BorderAction::execute(Logic* l, CustomTrigger*) { open_border(l, border, passable); }
void BorderAction::list_properties(base::Array* names, base::Array* values) const {
    PropertyList list(names, values);
    list.add("  border", border);
    list.add("  passable", int32_t(passable));
}
int32_t BorderAction::set_property(int32_t place, const char* text) {
    if (place == 0) border = to_number(text);
    else if (place == 1) passable = to_bool(text);
    return place - 2;
}

void GoalAction::construct() {
    begin(this, kTable);
    goal = 0;
    reached = false;
}
void GoalAction::execute(Logic* l, CustomTrigger*) { logic::set_checkmark(l, goal, reached); }
void GoalAction::list_properties(base::Array* names, base::Array* values) const {
    PropertyList list(names, values);
    list.add("  ObjID", goal);
    list.add("  value", reached);
}

void StopTrafficAction::construct() {
    begin(this, kTable);
    direction = 1;
}
void StopTrafficAction::execute(Logic* l, CustomTrigger*) { stop_traffic(l, direction); }
void StopTrafficAction::list_properties(base::Array* names, base::Array* values) const { PropertyList(names, values).add("  ori", direction); }

void PlayerParamAction::construct() {
    begin(this, kTable);
    player = param = 1;
    value = 0;
    replace = true;
}
void PlayerParamAction::execute(Logic* l, CustomTrigger*) {
    Player* const p = l->player(player);
    if (!p) return;
    if (replace) p->set(param, value);
    else p->add(param, value);
}
void PlayerParamAction::list_properties(base::Array* names, base::Array* values) const {
    PropertyList list(names, values);
    list.add("  PID", player);
    char text[64];
    std::snprintf(text, sizeof text, "  %d:%s", param, name_of_param(param));
    list.add("  Param", text);
    list.add("  value", value);
    list.add("  mode", replace ? "0:set" : "1:update"); // a fault of the original: when it is set, 0 means "update"
}
int32_t PlayerParamAction::set_property(int32_t place, const char* text) {
    switch (place) {
    case 0: player = to_number(text); break;
    case 1: param = to_number(text); break;
    case 2: value = to_number(text); break;
    case 3: replace = to_bool(text); break;
    }
    return place - 4;
}

void take_loot_from_all(Logic* l) {
    for (int32_t i = 0; i < l->thing_count; ++i)
        if (Unit* const u = find_unit(l, i)) u->info->status &= ~status::kHasLoot;
}
void GiveLootAction::construct() {
    begin(this, kTable);
    unit = 0;
}
void GiveLootAction::execute(Logic* l, CustomTrigger*) {
    take_loot_from_all(l);
    if (Unit* const u = find_unit(l, unit)) u->info->status |= status::kHasLoot;
}
void GiveLootAction::list_properties(base::Array* names, base::Array* values) const { PropertyList(names, values).add("  ID", unit); }
} // namespace hgn::triggers
