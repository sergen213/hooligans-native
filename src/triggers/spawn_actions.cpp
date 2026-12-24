#include "triggers/spawn_actions.h"
#include "triggers/actions.h"
#include "triggers/arrivals.h"
#include <cstdio>

namespace hgn::triggers {
namespace {
constexpr int32_t kLeader = int32_t(UnitKind::Leader), kHooligan = int32_t(UnitKind::Hooligan);
bool gets_shots(int32_t kind) { return kind == kHooligan || kind == kLeader; } // with a better weapon
constexpr int32_t kShots = 3;
void set_weapon_level(Unit* u, int32_t level) { port::virtual_call<void>(u, 105, level); }

// One of the buildings that stand and belong to nobody or to the team. The caller keeps the list of them until its units exist: the
// comparison with the original wants the blocks of the heap in the same order.
ContainerThing* choose_building(Logic* l, const Numbers& numbers, int32_t team, const LocalNumbers& good) {
    for (int32_t i = 0; i < numbers.count; ++i) {
        ContainerThing* const b = find_container(l, numbers[i]);
        if (!b || kind_of_action(b) != 0) continue;
        if (b->owner() == kNobody || b->owner() == team) good->append(numbers[i]);
    }
    return good->count ? find_container(l, (*good)[random_up_to(good->count - 1)]) : nullptr;
}

// Tells the computer opponents which units an objective is for. The original never gives the text back.
void announce_units(Logic* l, int32_t objective, const Numbers& units) {
    constexpr int32_t kUnits = 3, kBytesForUnit = 6;
    if (!units.count) return;                     // the original crashes
    char* const text = logic::allocate<char>(uint32_t(units.count * kBytesForUnit));
    char* end = text + std::sprintf(text, "%d", units[0]);
    for (int32_t i = 1; i < units.count; ++i) end += std::sprintf(end, ",%d", units[i]);
    logic::notify::opponent_objective(l, objective, kUnits, int32_t(guest::to_guest(text)));
}

// A chain of orders in the lists of the editor: 5 places for each, then one place for the type of a new one.
constexpr int32_t kOrderPlaces = 5;
void list_orders(PropertyList& list, const Plan* first) {
    static constexpr const char* kNames[] = {"unk", "cancel", "hold", "selection", "groupselection", "goto", "fuckoff", "gotothing", "attack", "shoot", "throw", "molotov", "pickup", "subthrow",
        "enter", "loot", "getmoney", "leave", "chant", "baricade", "get dope", "burgle", "bomb", "berserk", "flirt", "hijack", "rave", "patroll", "addtogroup", "spawn", "group", "flee", "panic",
        "bored", "arrested", "jailed"};
    list.add_name("  command");
    for (const Plan* o = first; o; o = o->next.get()) {
        list.add_value(uint32_t(o->action) < std::size(kNames) ? kNames[o->action] : "unk");
        list.add("  par1", o->target);
        list.add("  par2", o->detail);
        list.add("  fast", o->fast);
        list.add("  mot", o->motivation);
        list.add_name("  queue");
    }
    list.add_value("n (a,e,g,h,l,s,x)");
}
int32_t set_in_orders(Ptr<Plan>& first, int32_t place, const char* text) {
    Ptr<Plan>* here = &first;
    for (; *here; place -= kOrderPlaces, here = &(*here)->next) {
        Plan& o = **here;
        switch (place) {
        case 0:
            base::destroy_object(&o);
            here->value = guest::to_guest(plan_from_text(text));
            return -1;
        case 1: o.target = to_number(text); break;
        case 2: o.detail = to_number(text); break;
        case 3: o.fast = to_bool(text); break;
        case 4: o.motivation = to_float(text); break;
        }
    }
    if (place == 0) here->value = guest::to_guest(plan_from_text(text));
    return place - 1;
}
void copy_numbers(Numbers& to, const Numbers& from) {
    to.set_count(from.count);
    for (int32_t i = 0; i < from.count; ++i) to[i] = from[i];
}
} // namespace

void SpawnAction::construct() {
    begin(this, kTable);
    logic::initialize(buildings);
    logic::initialize(units);
    team = 0;
}
void SpawnAction::on_delete() {
    units.clear();
    buildings.clear();
    end_base(this);
}
void SpawnAction::execute(Logic* l, CustomTrigger*) {
    if (buildings.count <= 0) return;
    const LocalNumbers good;
    ContainerThing* const b = choose_building(l, buildings, team, good);
    if (!good->count) return;
    for (int32_t i = 0; i < units.count; ++i) {
        if (units[i] == kLeader) add_leader(l, LocalText("John Smith").get(), team, b);
        else add_unit(l, units[i], team, b);
    }
}
void SpawnAction::list_properties(base::Array* names, base::Array* values) const {
    PropertyList list(names, values);
    list.add("  #buildings", buildings, "   ID%d");
    list.add("  team", team);
    list.add("  unit types", units, "   %d");
}
int32_t SpawnAction::set_property(int32_t place, const char* text) {
    if (place == 0) {
        buildings.set_count(to_number(text));
        return -1;
    }
    --place;
    if (place >= 0 && place < buildings.count) buildings[place] = to_number(text);
    place -= buildings.count;
    if (place == 0) team = to_number(text);
    else if (place == 1) units.set_count(to_number(text));
    place -= 2;
    if (place >= 0 && place < units.count) units[place] = to_number(text);
    return place - units.count;
}
bool SpawnAction::read_buildings(Stream* s) {
    if (find_name(s, "ids:")) return read(s, buildings);
    buildings.set_count(1);
    return s->read_integer(&buildings[0]);
}
bool SpawnAction::write_buildings(Stream* s) const {
    write_name(s, "ids:");
    return write(s, buildings);
}

void SpawnWithOrdersAction::construct() {
    begin(this, kTable);
    in_building = false;
    logic::initialize(places);
    places.append(0);
    places.append(0);
    logic::initialize(units);
    team = kOpponents;
    objective = 0;
    orders = {};
    weapon_level = 0;
}
void SpawnWithOrdersAction::on_delete() {
    units.clear();
    places.clear();
    end_base(this);
}
void SpawnWithOrdersAction::create_units(Logic* l, Numbers& created) const {
    const LocalNumbers good;
    ContainerThing* const building = in_building ? choose_building(l, places, team, good) : nullptr;
    if (in_building && !good->count) return;
    for (int32_t i = 0; i < units.count; ++i) {
        Unit* const u = in_building ? add_unit(l, units[i], team, building) : add_unit_at(l, places[0], places[1], units[i], team);
        if (!u) continue;
        if (weapon_level) {
            set_weapon_level(u, weapon_level);
            if (gets_shots(units[i])) u->unit().ammo += kShots;
        }
        created.append(number_of(u));
        give_plans(u, orders.get());
    }
}
void SpawnWithOrdersAction::execute(Logic* l, CustomTrigger*) {
    const LocalNumbers created;
    create_units(l, *created);
    if (created->count >= 1 && objective) announce_units(l, objective, *created);
}
void SpawnWithOrdersAction::list_properties(base::Array* names, base::Array* values) const {
    PropertyList list(names, values);
    list.add("  in building", in_building);
    if (in_building) list.add("  build#", places, "   b[%d]");
    else {
        list.add("  x", places[0]);
        list.add("  y", places[1]);
    }
    list.add("  unit#", units, "   type[%d]");
    list.add("  team", team);
    list.add("  objectveid", objective);
    list.add("  weapongr", weapon_level);
    list_orders(list, orders.get());
}
int32_t SpawnWithOrdersAction::set_property(int32_t place, const char* text) {
    if (place == 0) {
        if (to_bool(text) == in_building) return -1;
        places.clear();
        in_building = !in_building;
        if (!in_building) {
            places.append(0);
            places.append(0);
        }
        return -1;
    }
    if (in_building) {
        if (place == 1) {
            places.set_count(to_number(text));
            return -1;
        }
        place -= 2;
        if (place >= 0 && place < places.count) {
            places[place] = to_number(text);
            return -1;
        }
        place -= places.count;
    } else {
        if (place == 1 || place == 2) places[place - 1] = to_number(text);
        place -= 3;
    }
    if (place == 0) {
        units.set_count(to_number(text));
        return -1;
    }
    --place;
    if (place >= 0 && place < units.count) {
        units[place] = to_number(text);
        return -1;
    }
    place -= units.count;
    if (place == 0) team = to_number(text);
    else if (place == 1) objective = to_number(text);
    else if (place == 2) weapon_level = to_number(text);
    return set_in_orders(orders, place - 3, text);
}
bool SpawnWithOrdersAction::read_orders(Stream* s) {
    const port::Temporary<bool> any;
    if (!find_name(s, "comm:")) return true;
    s->read_bool(&*any);
    if (*any) orders.value = base::part_of_class(base::load_object(base::kLogic, s, nullptr), ".?AVPsychicPlanItem@@");
    return true;
}
bool SpawnWithOrdersAction::write_orders(Stream* s) const {
    write_name(s, "comm:");
    s->write_byte(bool(orders));
    if (orders) base::save_object(base::kLogic, orders.get(), s, 0);
    return true;
}

void CommandAction::construct() {
    begin(this, kTable);
    new_units = false;
    logic::initialize(units);
    in_container = false;
    x = y = team = 0;
    orders = {};
    objective = 0;
}
void CommandAction::on_delete() {
    units.clear();
    end_base(this);
}
void CommandAction::execute(Logic* l, CustomTrigger*) {
    const LocalNumbers commanded;
    ContainerThing* const container = new_units && in_container ? find_container(l, x) : nullptr;
    const auto find = [&](int32_t entry) {
        if (!new_units) return find_unit(l, entry);
        if (in_container) return container ? add_unit(l, entry, team, container) : nullptr;
        return add_unit_at(l, x, y, entry, team);
    };
    for (int32_t i = 0; i < units.count; ++i) {
        Unit* const u = find(units[i]);
        if (!u) continue;
        commanded->append(number_of(u));
        give_plans(u, orders.get());
    }
    if (objective) announce_units(l, objective, *commanded);
}
void CommandAction::list_properties(base::Array* names, base::Array* values) const {
    PropertyList list(names, values);
    list.add("  create new", new_units);
    if (!new_units) list.add("  unit ids", units, "   %d:");
    else {
        list.add("  in cont", in_container);
        if (in_container) list.add("  build id", x);
        else {
            list.add("  place x", x);
            list.add("  place y", y);
        }
        list.add("  types", units, "   %d:");
        list.add("  team", team);
    }
    list.add("  objective", objective);
    list_orders(list, orders.get());
}
int32_t CommandAction::set_property(int32_t place, const char* text) {
    if (place == 0) {
        new_units = to_bool(text);
        return -1;
    }
    --place;
    if (new_units) {
        if (place == 0) {
            in_container = to_bool(text);
            return -1;
        }
        const int32_t coordinates = in_container ? 1 : 2;
        if (place <= coordinates) {
            (place == 1 ? x : y) = to_number(text);
            return -1;
        }
        place -= 1 + coordinates;
    }
    if (place == 0) {
        units.set_count(to_number(text));
        return -1;
    }
    --place;
    if (place < units.count) {
        units[place] = to_number(text);
        return -1;
    }
    place -= units.count;
    if (new_units && place-- == 0) {
        team = to_number(text);
        return -1;
    }
    if (place == 0) objective = to_number(text);
    return set_in_orders(orders, place - 1, text);
}
bool CommandAction::read_units(Stream* s) {
    if (find_name(s, "obj:")) s->read_integer(&objective);
    return read(s, units);
}
bool CommandAction::write_units(Stream* s) const {
    write_named(s, "obj:", objective);
    return write(s, units);
}

void TrainAction::construct() {
    begin(this, kTable);
    delay = train = station = 0;
    logic::initialize(passengers);
    team = 0;
}
void TrainAction::on_delete() {
    passengers.clear();
    end_base(this);
}
void TrainAction::execute(Logic* l, CustomTrigger*) {
    auto* const t = logic::allocate<TrainTrigger>();
    t->construct_for(train, uint32_t(delay));
    copy_numbers(t->passengers, passengers);
    t->station = station;
    t->team = team;
    insert(l, t, uint32_t(delay));
}
void TrainAction::list_properties(base::Array* names, base::Array* values) const {
    PropertyList list(names, values);
    list.add("  trainid", train);
    list.add("  stationid", station);
    list.add("  delay", delay);
    list.add("  player", team);
    list.add("  unit types", passengers, "   %d");
}
int32_t TrainAction::set_property(int32_t place, const char* text) {
    switch (place) {
    case 0: train = to_number(text); break;
    case 1: station = to_number(text); break;
    case 2: delay = to_number(text); break;
    case 3: team = to_number(text); break;
    case 4: passengers.set_count(to_number(text)); break;
    }
    place -= 5;
    if (place >= 0 && place < passengers.count) passengers[place] = to_number(text);
    return place - passengers.count;
}
void TramAction::construct() {
    TrainAction::construct();
    begin(this, kTable);
    from_x = from_y = stop_x = stop_y = 0;
}
void TramAction::execute(Logic* l, CustomTrigger*) {
    TramTrigger* const t = create<TramTrigger>();
    t->vehicle = train;
    copy_numbers(t->passengers, passengers);
    t->team = t->player = team;
    t->from_x = from_x;
    t->from_y = from_y;
    t->stop_x = stop_x;
    t->stop_y = stop_y;
    insert(l, t, uint32_t(delay));
}
void TramAction::list_properties(base::Array* names, base::Array* values) const {
    TrainAction::list_properties(names, values);
    PropertyList list(names, values);
    list.add("  beginX", from_x);
    list.add("  beginY", from_y);
    list.add("  stopX", stop_x);
    list.add("  stopY", stop_y);
}
int32_t TramAction::set_property(int32_t place, const char* text) {
    place = TrainAction::set_property(place, text);
    switch (place) {
    case 0: from_x = to_number(text); break;
    case 1: from_y = to_number(text); break;
    case 2: stop_x = to_number(text); break;
    case 3: stop_y = to_number(text); break;
    }
    return place - 4;
}

void VehicleAction::construct() {
    begin(this, kTable);
    logic::initialize(passengers);
    name = {};
    base::set_text(&name, "Vehicle020-mebus");
    driver = int32_t(UnitKind::RiotSquad);
    team = kPolice;
    x = y = direction = to_x = to_y = objective = tunnel_after = weapon_level = 0;
}
void VehicleAction::on_delete() {
    passengers.clear();
    end_base(this);
}
void VehicleAction::drive_through_tunnel(Logic* l, Car* car) const {
    constexpr int32_t kBelow = -3;
    constexpr uint32_t kSteps = 44;
    if (!tunnel_after) return;
    insert(l, create<SetHeightEvent>(car->number(), kBelow), uint32_t(tunnel_after));
    insert(l, create<SetHeightEvent>(car->number(), 0), uint32_t(tunnel_after) + kSteps);
}
void VehicleAction::execute(Logic* l, CustomTrigger*) {
    const LocalNumbers created;
    Car* const car = add_car(l, x, y, direction, picture_number(l, name.get()), name.get());
    if (!car) return;
    const auto arm = [this](Unit* u) {
        set_weapon_level(u, weapon_level);
        if (weapon_level && gets_shots(driver)) u->unit().ammo = kShots; // a fault of the original: the driver's kind decides for the passengers
    };
    if (Unit* const u = driver ? add_unit(l, driver, team, &car->thing) : nullptr) {
        created->append(number_of(u));
        u->set_plan(logic::make_plan(logic::plans::kGoto, to_x, to_y, 1.0f, false));
        arm(u);
    }
    drive_through_tunnel(l, car);
    for (int32_t i = 0; i < passengers.count; ++i) {
        Unit* const u = add_unit(l, passengers[i], team, &car->thing);
        if (!u) continue;
        arm(u);
        created->append(number_of(u));
    }
    if (objective) announce_units(l, objective, *created);
}
void VehicleAction::list_properties(base::Array* names, base::Array* values) const {
    PropertyList list(names, values);
    list.add("  name", name);
    list.add("  dr type", driver);
    list.add("  dr team", team);
    list.add("  sx", x);
    list.add("  sy", y);
    list.add("  ori", direction);
    list.add("  dx", to_x);
    list.add("  dy", to_y);
    list.add("  objective", objective);
    list.add("  time z", tunnel_after);
    list.add("  weapon", weapon_level);
    list.add("  spawn#", passengers, "   type[%d]");
}
int32_t VehicleAction::set_property(int32_t place, const char* text) {
    int32_t* const numbers[] = {nullptr, &driver, &team, &x, &y, &direction, &to_x, &to_y, &objective, &tunnel_after};
    if (place == 0) replace_text(name, text);
    else if (place > 0 && place < int32_t(std::size(numbers))) *numbers[place] = to_number(text);
    else if (place == 10) weapon_level = to_number(text) % 4;
    if (place == 11) {
        passengers.set_count(to_number(text));
        return -1;
    }
    place -= 12;
    if (place >= 0 && place < passengers.count) passengers[place] = to_number(text);
    return place - passengers.count;
}
bool VehicleAction::read_passengers(Stream* s) {
    if (!find_name(s, "xtra:")) return true;
    s->read_integer(&tunnel_after);
    return read(s, passengers);
}
bool VehicleAction::write_passengers(Stream* s) const {
    write_named(s, "xtra:", tunnel_after);
    write(s, passengers);
    return true;
}

void PlayerBusAction::construct() {
    VehicleAction::construct();
    logic::initialize(leaders);
    begin(this, kTable);
    leaders.set_count(2);
}
void PlayerBusAction::on_delete() {
    leaders.clear();
    passengers.clear();
    end_base(this);
}
namespace {
// A custom trigger made in the way the level editor does it, from place 4 on: message, then conditions and actions.
template <size_t N> CustomTrigger* trigger_from_texts(const char* const (&texts)[N]) {
    CustomTrigger* const t = create<CustomTrigger>();
    int32_t place = 4;
    for (const char* const text : texts) t->set_property(place++, LocalText(text).get());
    return t;
}
} // namespace
void PlayerBusAction::execute(Logic* l, CustomTrigger*) {
    constexpr int32_t kBus = 354, kStartX = -3, kStartY = 40, kDirection = 1;
    picture_number(l, name.get());                // adds the name to the library when it is new
    const LocalNumbers created;
    Car* const bus = find_car(l, kBus);
    if (!bus) return;
    Thing* const thing = &bus->thing;
    logic::move_thing(l, thing->info.get(), kStartX, kStartY, 0, kDirection);
    bus->set_owner(kHuman);
    if (driver) {
        if (Unit* const u = add_unit(l, driver, team, thing)) {
            created->append(number_of(u));
            u->set_plan(logic::make_plan(logic::plans::kGoto, to_x, to_y, 1.0f, false));
        }
    } else if (Driver* const d = bus->driver.get()) {
        constexpr int32_t kDriveToMen = 6;
        if (auto* const man = guest::ptr<Driver>(base::part_of_class(l->thing(d->number()), ".?AVHLTBusDriver@@"))) {
            original::call<int32_t(Driver*, int32_t)>(0x1001c980, man, kDriveToMen);
            man->set_x(port::virtual_call<int32_t>(thing, 60));
            man->set_y(port::virtual_call<int32_t>(thing, 61));
        }
    }
    drive_through_tunnel(l, bus);
    for (int32_t i = 0; i < passengers.count; ++i)
        if (const Unit* const u = add_unit(l, passengers[i], team, thing)) created->append(number_of(u));
    if (objective) announce_units(l, objective, *created);

    char number[16];
    std::snprintf(number, sizeof number, "%d", bus->number());
    // Won, and two goals reached, as soon as somebody is in the bus.
    insert(l, trigger_from_texts({"16", "1", "thing", number, "7", ">", "0", "3", "victory", "1", "1", "ov", "1", "1", "ov", "2", "1"}), 3);
    // Lost when the bus does what only a destroyed one does.
    insert(l, trigger_from_texts({"15", "1", "thing", number, "1", "=", "1.0", "1", "victory", "1", "0"}), 4);
}
void PlayerBusAction::list_properties(base::Array* names, base::Array* values) const {
    VehicleAction::list_properties(names, values);
    PropertyList list(names, values);
    list.add("  leader1", leaders[0]);
    list.add("  leader2", leaders[1]);
}
int32_t PlayerBusAction::set_property(int32_t place, const char* text) {
    place = VehicleAction::set_property(place, text);
    if (place == 0 || place == 1) leaders[place] = to_number(text);
    return place - 2;
}

void TicketManAction::construct() {
    begin(this, kTable);
    x = y = brothel = 0;
}
void TicketManAction::execute(Logic* l, CustomTrigger*) {
    constexpr int32_t kStrangers = 4;             // a player of his own
    Unit* const man = add_unit_at(l, x, y, int32_t(UnitKind::Suit), kStrangers);
    if (!man) return;
    man->set_plan(logic::make_plan(logic::plans::kGotoThing, brothel, 0, 1.1f, true));
    take_loot_from_all(l);
    man->info->status |= status::kHasLoot;
}
void TicketManAction::list_properties(base::Array* names, base::Array* values) const {
    PropertyList list(names, values);
    list.add("  x", x);
    list.add("  y", y);
    list.add("  brothel", brothel);
}
int32_t TicketManAction::set_property(int32_t place, const char* text) {
    if (place == 0) x = to_number(text);
    else if (place == 1) y = to_number(text);
    else if (place == 2) brothel = to_number(text);
    return place - 3;
}
} // namespace hgn::triggers
