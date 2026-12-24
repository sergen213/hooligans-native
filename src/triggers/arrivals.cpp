#include "triggers/arrivals.h"
#include "base/rtti.h"
#include "triggers/victory.h"
#include <cstdio>

namespace hgn::triggers {
using original::call;

void TrainTrigger::construct_for(int32_t v, uint32_t t) {
    Event::construct();
    time = t;
    logic::initialize(passengers);
    begin(this, kTable);
    vehicle = v;
    station = team = 0;
}
void TrainTrigger::on_delete() {
    passengers.clear();
    end_base(this);
}
void TrainTrigger::execute(Logic* l) {
    void* const train = guest::ptr(base::part_of_class(l->thing(vehicle), ".?AVHLTTrain@@"));
    if (!train) return;
    call<void(void*)>(0x1001f500, train);         // starts it at the edge of the map
    call<void(void*, int32_t)>(0x1001f5a0, train, station);
    static_cast<Car*>(train)->set_owner(team);
    for (int32_t i = 0; i < passengers.count; ++i) call<void(void*, int32_t)>(0x1001f560, train, passengers[i]);
}
void TrainTrigger::describe(char* text) const { std::sprintf(text, "%3d: train", time); }
char* TrainTrigger::title(char* text) const { return std::strcpy(text, "Train arival"); }
void TrainTrigger::print() const {
    base::debug("TriggerTrainArrival ");
    Event::print();
}
void TrainTrigger::list_properties() {
    Event::list_properties();
    PropertyList list = PropertyList::of_editor();
    list.add("train", vehicle);
    list.add("station", station);
    list.add("team", team);
    list.add("#units", passengers, "->%d");
}
int32_t TrainTrigger::set_property(int32_t place, const char* text) {
    place = Event::set_property(place, text);
    switch (place) {
    case 0: vehicle = to_number(text); break;
    case 1: station = to_number(text); break;
    case 2: team = to_number(text); break;
    case 3: passengers.set_count(to_number(text)); break;
    }
    place -= 4;
    if (place >= 0 && place < passengers.count) passengers[place] = to_number(text);
    return place - passengers.count;
}
bool TrainTrigger::read_team(Stream* s) {
    if (find_name(s, "team:", 16)) s->read_integer(&team);
    else team = kHuman;                           // levels of early versions
    return true;
}

void TramTrigger::construct() {
    TrainTrigger::construct();
    begin(this, kTable);
    from_x = from_y = stop_x = stop_y = player = 0;
}
void TramTrigger::execute(Logic* l) {
    constexpr int32_t kStay = 360;                // steps at the stop
    Car* const tram = find_car(l, vehicle);
    if (!tram) return;
    Driver* driver = tram->driver.get();
    if (!driver) {
        auto* const conductor = add_conductor(l);
        tram->thing.enter(&conductor->unit); // gets in
        conductor->station_x = stop_x;
        conductor->station_time = kStay;
        driver = reinterpret_cast<Driver*>(conductor);
    }
    tram->set_owner(player);
    tram->thing.set_x(from_x);
    tram->thing.set_y(from_y);
    tram->leave_road();
    driver->set_x(from_x);
    driver->set_y(from_y);
    if (auto* const conductor = guest::ptr<logic::TrainConductor>(base::part_of_class(driver, ".?AVHLTTrainConducter@@"))) {
        call<void(logic::TrainConductor*)>(0x1001fb30, conductor); // starts from the beginning
        conductor->station_time = kStay;
    }
    for (int32_t i = passengers.count - 1; i >= 0; --i) {
        if (passengers[i] == int32_t(UnitKind::Leader)) add_leader(l, LocalText("John Smith").get(), player, &tram->thing);
        else add_unit(l, passengers[i], player, &tram->thing);
        passengers.erase(i);
    }
}
void TramTrigger::describe(char* text) const { std::sprintf(text, "%3d: tram", time); }
char* TramTrigger::title(char* text) const { return std::strcpy(text, "Tram arival"); }
void TramTrigger::print() const {
    base::debug("HLTriggerTram ");
    Event::print();
}
void TramTrigger::list_properties() {
    TrainTrigger::list_properties();
    PropertyList list = PropertyList::of_editor();
    list.add("beginx", from_x);
    list.add("beginy", from_y);
    list.add("stopx", stop_x);
    list.add("stopy", stop_y);
    list.add("pid", player);
}
int32_t TramTrigger::set_property(int32_t place, const char* text) {
    place = TrainTrigger::set_property(place, text);
    switch (place) {
    case 0: from_x = to_number(text); break;
    case 1: from_y = to_number(text); break;
    case 2: stop_x = to_number(text); break;
    case 3: stop_y = to_number(text); break;
    case 4: player = to_number(text); break;
    }
    return place - 5;
}

void PlayerBusTrigger::construct() {
    Event::construct();
    begin(this, kTable);
}
void PlayerBusTrigger::execute(Logic* l) {
    constexpr int32_t kBus = 437, kStartX = 67, kStartY = -10, kDirection = 5, kPicture = 22, kTouristGroups = 7;
    constexpr uint32_t kFirstTest = 24;
    Car* const bus = find_car(logic::world(), kBus);
    if (!bus) return;
    Thing* const inside = &bus->thing;
    logic::move_thing(l, inside->info.get(), kStartX, kStartY, 0, kDirection);
    bus->driver->set_x(kStartX);
    bus->driver->set_y(kStartY);
    bus->leave_road();
    call<void(Thing*, int32_t)>(0x10026a50, inside, kPicture);
    const int32_t man = picture_number(l, LocalText("Innocent15-suit").get());
    const int32_t woman = picture_number(l, LocalText("Innocent16-chick").get());
    constexpr int32_t kSupporter = int32_t(UnitKind::Supporter);
    for (int32_t i = 0; i < kTouristGroups; ++i)
        for (const int32_t kind : {kSupporter, man, woman}) add_unit(l, kind, kNobody, inside);
    add_unit(l, kSupporter, kNobody, inside);
    auto* const test = logic::allocate<BusLeavesTrigger>();
    test->construct_for_bus(bus);
    insert(l, test, kFirstTest);
}
void PlayerBusTrigger::describe(char* text) const { std::sprintf(text, "%3d: player bus", time); }
char* PlayerBusTrigger::title(char* text) const { return std::strcpy(text, "Playerbus arival"); }
void PlayerBusTrigger::print() const {
    base::debug("TriggerPlayerBus ");
    Event::print();
}

void SpawnInBuildingTrigger::construct() {
    Event::construct();
    begin(this, kTable);
    building = owner = kind = 0;
}
void SpawnInBuildingTrigger::execute(Logic* l) {
    if (ContainerThing* const b = find_building(l, building)) add_unit(l, kind, owner, b);
}
void SpawnInBuildingTrigger::describe(char* text) const { std::sprintf(text, "%3d: unit spawn", time); }
void SpawnInBuildingTrigger::print() const {
    base::debug("TriggerSpawnInBuilding ");
    Event::print();
}
void SpawnLeaderTrigger::construct() {
    SpawnInBuildingTrigger::construct();
    begin(this, kTable);
    name = {};
}
void SpawnLeaderTrigger::execute(Logic* l) {
    if (ContainerThing* const b = find_building(l, building)) add_leader(l, name.get(), owner, b); // the original crashes without a building
}
void SpawnLeaderTrigger::describe(char* text) const { std::sprintf(text, "%3d: leader spawn", time); }
void SpawnLeaderTrigger::print() const {
    base::debug("TriggerSpawnLeaderInBuilding ");
    Event::print();
}
} // namespace hgn::triggers
