// Where the functions of buildings, vehicles, objects and the simulation itself sit in Logix.dll.
#include "base/stream.h"
#include "logic/bind.h"
#include "logic/buildings.h"
#include "logic/create.h"
#include "logic/info.h"
#include "logic/objects.h"
#include "logic/simulation.h"
#include "logic/spawn.h"
#include "logic/vehicles.h"
#include <format>
#include <string>
#include <vector>

namespace hgn::logic {
namespace {
using base::XIIIStream;
template <class T> T* create_default(void*) { return make<T>(); }
VehicleInfo* create_vehicle_info(void*) { return make_vehicle_info(); }
BuildingInfo* create_building_info(void*) { return construct(allocate<BuildingInfo>()); }
PubInfo* create_pub_info(void*) { return construct(allocate<PubInfo>()); }
// The file knows cars and their drivers by the thing inside of the object.
template <class T> ContainerThing* create_car_thing(void*) { return &make<T>()->thing; }
Thing* create_bus_driver(void*) { return &make<BusDriver>()->thing; }
Unit* create_conductor(void*) { return &make<TrainConductor>()->unit; }
ShackInfo* construct_shack(ShackInfo* s) {
    construct(static_cast<ContainerInfo*>(s));
    s->table = table(Table::ShackInfo);
    set_store_defaults(s);
    return s;
}

// ---- small functions of the virtual tables --------------------------------------------------------------
template <int32_t kValue> int32_t number(void*) { return kValue; }
template <bool kValue> bool answer(void*) { return kValue; }
template <bool kValue> bool answer_about(void*, uint32_t) { return kValue; }
void nothing(void*, uint32_t) {}
double no_strength(void*) { return 0; }
double strength_of_car(void*) { return 10; }
template <int32_t ThingInfo::*Member> void set_member(Thing* t, int32_t v) { (*t->info).*Member = v; }
template <int32_t ThingInfo::*Member> int32_t get_member(const Thing* t) { return (*t->info).*Member; }
void set_direction_of(Thing* t, uint8_t v) { t->info->direction = v; }
int32_t door_x(const ContainerThing* c) { return c->info->x + c->inside().exit_x; }
int32_t door_y(const ContainerThing* c) { return c->info->y + c->inside().exit_y; }
ContainerThing* where(const Unit* u) { return u->inside.get(); }
int32_t layer_of_unit(const Unit* u) { return int32_t(u->unit().situation); }
void set_grade(Unit* u, int32_t v) { u->unit().weapon = v; }
int32_t money_in(const Building* b) { return static_cast<BuildingInfo&>(*b->info).money; }
void add_money(Building* b, int32_t v) { static_cast<BuildingInfo&>(*b->info).money += v; }
void set_kind_of_building(Building* b, int32_t v) { b->info->building_kind = v; }
void add_waiting_man(Pub* p, int32_t kind) { add_waiting(static_cast<PubInfo*>(p->info.get()), kind); }
uint8_t waiting_men(const Pub* p, int32_t kind) { return count_waiting(static_cast<const PubInfo*>(p->info.get()), kind); }
// The store is free: the player who gave the order does not matter.
template <void (*kGive)(Warehouse*, Unit*)> void from_store(Warehouse* w, Unit* u, Player*) { kGive(w, u); }
void hand_dope_to_leader(Warehouse* w, Leader* l, int32_t doses, Player*) { hand_out_dope(w, l, doses); }
void set_employer(Suit* s, int32_t player) { s->employer = player; }
void begin_job(Suit* s) { s->begin_job(); }
Vehicle* driven(const DriverPart* d) { return d->vehicle.get(); }
bool is_driving(const DriverPart* d) { return d->is_driving(); }
void set_driver_only(Vehicle* v, DriverPart* d) { v->driver = {guest::to_guest(d)}; }
void drive_on(Vehicle* v) { if (v->driver) port::virtual_call<void>(v->driver.get(), 0); }
template <int32_t ThingInfo::*Member> void set_driver_member(BusDriver* d, int32_t v) { (*d->thing.info).*Member = v; } // trains have the same place for it
void set_driver_direction(BusDriver* d, uint8_t v) { d->thing.info->direction = v; }
int32_t driver_number(const BusDriver* d) { return d->thing.info->number; }
void open_doors(Car* c) { c->thing.info->status &= ~kDriving; }
void close_doors(Car* c) { c->thing.info->status |= kDriving; }
void set_kind_of_car(Car* c, uint8_t kind) { set_kind(c, CarKind(kind)); }
void cover_ground_of_car(Car* c, uint8_t kind) { cover_ground(c, CarKind(kind)); }
void add_passenger(Train* t, int32_t kind) { t->passengers.append(kind); }
void start_again(TrainConductor* d) { d->passed_station = false; }
Lane* lane(Lane* l, int32_t x, int32_t y, int32_t direction, int32_t end_x, int32_t end_y, int32_t length) { return construct_lane(l, x, y, direction, end_x, end_y, length); }
void release_cloud(Fire* f) {
    base::destroy_object(f->ground.get());
    f->ground = {};
}
void step_driver(DriverPart* d) { step(reinterpret_cast<InnocentDriver*>(reinterpret_cast<uint8_t*>(d) - offsetof(InnocentDriver, driver_part))); }
void release_sector(ThingSector* s) { base::destroy_object(s->things.get()); }

bool save_pushable(PushableThing* t, XIIIStream* s) { return save(&t->pushable, s); }
bool load_pushable(PushableThing* t, XIIIStream* s) { return load(&t->pushable, s); }
bool save_car(ContainerThing* t, XIIIStream* s) { return save(&car_of(t)->pushable, s); }

// Descriptions for the developers.
void describe(char* out, const std::string& text) { std::memcpy(out, text.c_str(), text.size() + 1); }
template <const char* const& kText> void describe_as(void*, char* out) { describe(out, kText); }
constexpr const char *kNothing = "", *kDopeHouse = "dopehouse\n", *kStore = "shack", *kWeaponShop = "weaponshop\n", *kPushable = "pushable\n";
void describe_pub(Pub* p, char* out) { describe(out, std::format("pub -- owned by player {}\n", p->owner())); }
void describe_sex_shop(const SexShop* s, char* out) { describe(out, std::format("sexshop: {} whores\n", static_cast<BuildingInfo&>(*s->info).suit_chick)); }
void describe_hangout(const SuitHangout* s, char* out) { describe(out, std::format("suithangout: {} suits\n", static_cast<BuildingInfo&>(*s->info).suit_chick)); }
void describe_cup(const Cup* c, char* out) {
    const ThingInfo& i = *c->info;
    describe(out, i.owner ? std::format("cup carried by {}\n", i.owner) : std::format("cup on ground ({},{})\n", i.x, i.y));
}
void describe_flowers(const FlowerBed* f, char* out) { describe(out, std::format("bloembollen {}\n", f->info->status & status::kAlive ? "intact" : "trashed")); }
void describe_baricade(const Baricade* b, char* out) { describe(out, std::format("baricade : border {}\n", b->border)); }
void describe_fence(const Fence* f, char* out) { describe(out, std::format("lvl11 border: {}\n", f->border)); }
void describe_car(ContainerThing* t, char* out) {
    Car* const c = car_of(t);
    const int32_t number = static_cast<VehicleInfo&>(*t->info).driver;
    describe(out, c->driver ? std::format("car - driven by {} ({})\n", c->driver->number(), number) : std::format("car - not driven ({})\n", number));
}

// ---- the exported interface -----------------------------------------------------------------------------
ThingInfo* create_thing(const char* name, int32_t x, int32_t y, int32_t z, uint8_t direction, int32_t owner) { return create(world(), name, x, y, z, direction, owner); }
void set_picture_name(ThingInfo* i, const char* name) { i->picture = picture_number(world(), name); }
void load_sectors(XIIIStream* s) {
    auto* const cells = static_cast<KnowledgeMap*>(static_cast<GameObject*>(base::load_object(base::kLogic, s, nullptr)));
    if (cells) replace_sectors(world(), cells);
}

constexpr port::Binding kCreation[] = {
    at<&create_default<Bank>>(0x10004070, "create_Bank"), at<&create_default<PublicBuilding>>(0x100069e0, "create_PublicBuilding"), at<&create_default<Building>>(0x100044c0, "create_Building"),
    at<&create_default<DopeHouse>>(0x10005360, "create_DopeHouse"), at<&create_default<Warehouse>>(0x100056d0, "create_Warehouse"), at<&create_default<Pub>>(0x10005dd0, "create_Pub"),
    at<&create_default<SexShop>>(0x10006b80, "create_SexShop"), at<&create_default<SuitHangout>>(0x10006f50, "create_SuitHangout"), at<&create_default<WeaponShop>>(0x100073d0, "create_WeaponShop"),
    at<&create_default<RiotOfficer>>(0x10007a90, "create_RiotOfficer"), at<&create_default<Police>>(0x10009060, "create_Police"), at<&create_default<Unit>>(0x1000ad20, "create_Unit"),
    at<&create_default<Biker>>(0x10011230, "create_Biker"), at<&create_default<Bulch>>(0x100126b0, "create_Bulch"), at<&create_default<Chick>>(0x10012f60, "create_Chick"),
    at<&create_default<HardCore>>(0x10013690, "create_HardCore"), at<&create_default<Hooligan>>(0x10014560, "create_Hooligan"),
    at<&create_default<InnocentDriver>>(0x10014d30, "create_InnocentDriver"), at<&create_default<Leader>>(0x10015130, "create_Leader"), at<&create_default<Rat>>(0x10015aa0, "create_Rat"),
    at<&create_default<Raver>>(0x10015d40, "create_Raver"), at<&create_default<ShopOwner>>(0x10016210, "create_ShopOwner"), at<&create_default<Suit>>(0x10016e70, "create_Suit"),
    at<&create_default<Supporter>>(0x100177e0, "create_Supporter"), at<&create_default<Traffic>>(0x1001a210, "create_Traffic"), at<&create_default<Fire>>(0x1001b2e0, "create_Fire"),
    at<&create_default<Cup>>(0x1001b7e0, "create_Cup"), at<&create_default<TearGas>>(0x1001bd90, "create_TearGas"), at<&create_default<FlowerBed>>(0x1001c3e0, "create_FlowerBed"),
    at<&create_default<Thing>>(0x100258b0, "create_Thing"), at<&create_default<ContainerThing>>(0x10025a40, "create_ContainerThing"), at<&create_default<Baricade>>(0x10025b90, "create_Baricade"),
    at<&create_default<PushableThing>>(0x10025cf0, "create_PushableThing"), at<&create_default<Fence>>(0x10027b20, "create_Fence"), at<&create_default<Map>>(0x10027e20, "create_Map"),
    at<&create_default<ThingSector>>(0x10027ff0, "create_ThingSector"), at<&create_default<Logic>>(0x1004c4b0, "create_Logic"), at<&create_default<Vertex>>(0x100643e0, "create_Vertex"),
    at<&create_default<SectorBorder>>(0x100645c0, "create_SectorBorder"), at<&create_default<Sector>>(0x10064c70, "create_Sector"), at<&create_default<Sectors>>(0x100651f0, "create_Sectors"),
    at<&create_default<SectorPath>>(0x10065580, "create_SectorPath"), at<&create_default<KnowledgeMap>>(0x10065db0, "create_KnowledgeMap"),
    at<&construct_thing<Building>>(0x100048b0, "Building::construct_thing"), at<&construct_thing<Bank>>(0x100041f0, "Bank::construct_thing"),
    at<&construct_thing<DopeHouse>>(0x10005420, "DopeHouse::construct_thing"), at<&construct_thing<Warehouse>>(0x10005780, "Warehouse::construct_thing"),
    at<&construct_thing<PoliceStation>>(0x10005c50, "PoliceStation::construct_thing"), at<&construct_thing<Pub>>(0x10006890, "Pub::construct_thing"),
    at<&construct_thing<SexShop>>(0x10006c40, "SexShop::construct_thing"), at<&construct_thing<SuitHangout>>(0x100070a0, "SuitHangout::construct_thing"),
    at<&construct_thing<WeaponShop>>(0x10007640, "WeaponShop::construct_thing"), at<&construct_thing<RiotOfficer>>(0x10007bb0, "RiotOfficer::construct_thing"),
    at<&construct_thing<Police>>(0x10009490, "Police::construct_thing"), at<&construct_thing<Unit>>(0x1000beb0, "Unit::construct_thing"),
    at<&construct_thing<Thing>>(0x10026320, "Thing::construct_thing"), at<&construct_thing<ContainerThing>>(0x10026790, "ContainerThing::construct_thing"),
    at<&construct_thing<Baricade>>(0x10026b70, "Baricade::construct_thing"), at<&construct_thing<Pushable>>(0x100270a0, "Pushable::construct_thing"),
    at<&construct_thing<PushableThing>>(0x100275a0, "PushableThing::construct_thing"), at<&construct_thing<Fence>>(0x10027c60, "Fence::construct_thing"),
    at<&construct_thing<Brain>>(0x10063e40, "Brain::construct_thing"), at<&construct_thing<PoliceContainer>>(0x1001a100, "PoliceContainer::construct_thing"),
    at<&construct_thing<Vehicle>>(0x1001a130, "Vehicle::construct_thing"), at<&construct_thing<DriverPart>>(0x1001a180, "DriverPart::construct_thing"),
    at<&construct_thing<Traffic>>(0x1001a950, "Traffic::construct_thing"), at<&construct_thing<ThingSector>>(0x10029320, "ThingSector::construct_thing"),
    at<&construct_thing<Map>>(0x10028180, "Map::construct_thing"), at<&construct_thing<Logic>>(0x1004cf60, "Logic::construct_thing"),
    at<&construct_thing<KnowledgeMap>>(0x10065c60, "KnowledgeMap::construct_thing"), at<&construct_thing<Supporter>>(0x10017a70, "Supporter::construct_thing"),
    at<&construct_thing<HardCore>>(0x10013750, "HardCore::construct_thing"), at<&construct_thing<Train>>(0x1001f350, "Train::construct_thing"),
    at<&construct_thing<TrainConductor>>(0x1001fa10, "TrainConductor::construct_thing"), at<&construct_thing<BusDriver>>(0x1001c910, "BusDriver::construct_thing"),
    at<&construct_thing<Car>>(0x1001dbf0, "Car::construct_thing"), at<&construct_thing<Fire>>(0x1001b5a0, "Fire::construct_thing"),
    at<&construct_thing<TearGas>>(0x1001c0d0, "TearGas::construct_thing"), at<&construct_thing<Bulch>>(0x10012760, "Bulch::construct_thing"),
    at<&construct_thing<Chick>>(0x10013210, "Chick::construct_thing"), at<&construct_thing<Hooligan>>(0x10014620, "Hooligan::construct_thing"),
    at<&construct_thing<InnocentDriver>>(0x10014ef0, "InnocentDriver::construct_thing"), at<&construct_thing<Leader>>(0x100151d0, "Leader::construct_thing"),
    at<&construct_thing<Raver>>(0x10015e10, "Raver::construct_thing"), at<&construct_thing<ShopOwner>>(0x100165d0, "ShopOwner::construct_thing"),
    at<&construct_thing<Suit>>(0x10017240, "Suit::construct_thing"),
    at<&create_car_thing<Car>>(0x1001cd70, "create_Car"), at<&create_car_thing<PoliceBus>>(0x1001ce60, "create_PoliceBus"), at<&create_car_thing<Train>>(0x1001d090, "create_Train"),
    at<&create_bus_driver>(0x1001c700, "create_BusDriver"), at<&create_conductor>(0x1001d1e0, "create_TrainConductor"), at<&create_vehicle_info>(0x10059f70, "create_VehicleInfo"),
    at<&create_building_info>(0x10059090, "create_BuildingInfo"), at<&create_pub_info>(0x100599a0, "create_PubInfo"), at<&construct_shack>(0x1005cfe0, "ShackInfo::construct"),
    at<&construct_cup>(0x1001b940, "Cup::construct"), at<&lane>(0x1001a860, "Lane::construct"),
    at<&spawn_unit>(0x10051730, "spawn_unit"), at<&spawn_unit_inside>(0x100510c0, "spawn_unit_inside"), at<&spawn_leader>(0x10050c70, "spawn_leader"), at<&spawn_leader_inside>(0x10050e70, "spawn_leader_inside"),
    at<&picture_number>(0x10051d80, "picture_number"), at<&create_building>(0x10053390, "create_building"), at<&create_store>(0x10053200, "create_store"), at<&create_car>(0x100538a0, "create_car"),
    at<&create_object>(0x10054080, "create_object"), at<&create>(0x10051ea0, "create"), at<&new_record, Cdecl>(0x1005a520, "CreateThingInfo"), at<&create_thing, Cdecl>(0x1005ad50, "CreateThing"),
    at<&set_picture_name, Cdecl>(0x1005ae20, "RenameThing"), at<&load_sectors, Cdecl>(0x1005ae40, "ReplacePathPlanning"),
};
constexpr port::Binding kThings[] = {
    at<&number<1>>(0x100040d0, "Thing::layer"), at<&number<0>>(0x100040e0, "Thing::container"), at<&set_member<&ThingInfo::x>>(0x100040f0, "Thing::set_x"), at<&set_member<&ThingInfo::y>>(0x10004100, "Thing::set_y"),
    at<&set_member<&ThingInfo::z>>(0x10004110, "Thing::set_z"), at<&get_member<&ThingInfo::owner>>(0x10004120, "Thing::owner"), at<&answer_about<false>>(0x10004150, "Thing::answers_no"),
    at<&answer<false>>(0x10004160, "ThingInfo::is_no"), at<&door_x>(0x10004170, "ContainerThing::entrance_x"), at<&door_y>(0x10004180, "ContainerThing::entrance_y"),
    at<&set_member<&ThingInfo::owner>>(0x10004190, "Thing::set_owner"), at<&answer<true>>(0x100041a0, "ContainerInfo::is_yes"), at<&answer<true>>(0x10004490, "is_yes"),
    at<&set_direction_of>(0x10005720, "Thing::set_direction"), at<&get_member<&ThingInfo::x>>(0x10007b10, "Thing::entrance_x"), at<&get_member<&ThingInfo::y>>(0x10007b20, "Thing::entrance_y"),
    at<&where>(0x10007b30, "Unit::container"), at<&layer_of_unit>(0x10007b40, "Unit::layer"), at<&set_grade>(0x10007b60, "Unit::set_weapon"), at<&nothing>(0x10007b50, "does_nothing"),
    at<&describe_as<kNothing>>(0x10026770, "Thing::describe"), at<&no_strength>(0x10026780, "Thing::strength"),
    at<static_cast<bool (*)(Cup*)>(&step)>(0x1001ba20, "Cup::step"), at<&give_cup>(0x1001bcb0, "Cup::give"), at<&describe_cup>(0x1001bc70, "Cup::describe"),
    at<static_cast<void (*)(FlowerBed*)>(&cover_ground)>(0x1001c490, "FlowerBed::cover_ground"), at<static_cast<bool (*)(FlowerBed*)>(&step)>(0x1001c5f0, "FlowerBed::step"), at<&trample>(0x1001c690, "FlowerBed::hurt"),
    at<&describe_flowers>(0x1001c6b0, "FlowerBed::describe"),
    at<static_cast<void (*)(Baricade*, int32_t)>(&connect)>(0x10026b90, "Baricade::connect"), at<&load_border>(0x10026bc0, "Baricade::load"), at<&save_border>(0x10026c70, "Baricade::save"),
    at<static_cast<bool (*)(Baricade*)>(&step)>(0x10026cf0, "Baricade::step"), at<&open_or_close>(0x10026dd0, "Baricade::open_or_close"), at<&describe_baricade>(0x10026f10, "Baricade::describe"),
    at<static_cast<void (*)(Baricade*, int32_t)>(&make_info)>(0x10026f30, "Baricade::make_info"),
    at<static_cast<void (*)(Fence*, int32_t)>(&connect)>(0x10027d20, "Fence::connect"), at<static_cast<void (*)(Fence*)>(&die)>(0x10027c80, "Fence::die"), at<&describe_fence>(0x10027d60, "Fence::describe"),
    at<static_cast<bool (*)(Pushable*, XIIIStream*)>(&save)>(0x100270c0, "Pushable::save"), at<static_cast<bool (*)(Pushable*, XIIIStream*)>(&load)>(0x10027160, "Pushable::load"),
    at<static_cast<bool (*)(Pushable*)>(&step)>(0x10027200, "Pushable::step"), at<static_cast<bool (*)(Pushable*, Unit*)>(&push)>(0x10027240, "Pushable::push"),
    at<static_cast<bool (*)(Pushable*, Car*)>(&push)>(0x100273f0, "Pushable::push(tram)"), at<&describe_as<kPushable>>(0x100275d0, "PushableThing::describe"),
    at<static_cast<void (*)(PushableThing*, int32_t)>(&make_info)>(0x100275f0, "PushableThing::make_info"), at<static_cast<bool (*)(PushableThing*)>(&step)>(0x100279f0, "PushableThing::step"),
    at<&save_pushable>(0x10027a50, "PushableThing::save"), at<&load_pushable>(0x10027a70, "PushableThing::load"),
    at<static_cast<bool (*)(Fire*, Logic*)>(&step)>(0x1001b740, "Fire::step"), at<&release_cloud>(0x1001b6a0, "Fire::release"), at<static_cast<void (*)(Fire*, int32_t)>(&set_radius)>(0x1001b5d0, "Fire::set_radius"),
    at<&mark_fire>(0x1001b6c0, "Fire::mark"), at<static_cast<bool (*)(TearGas*, Logic*)>(&step)>(0x1001c100, "TearGas::step"), at<static_cast<void (*)(TearGas*, int32_t, int32_t)>(&place)>(0x1001c2b0, "TearGas::place"),
    at<static_cast<void (*)(TearGas*, int32_t)>(&set_radius)>(0x1001c2d0, "TearGas::set_radius"), at<&mark_gas>(0x1001c230, "TearGas::mark"),
    at<&set_gas>(0x100664d0, "KnowledgeMap::set_gas"), at<&set_fire>(0x10066450, "KnowledgeMap::set_fire"),
    at<&load_lanes>(0x1001a330, "Traffic::load_lanes"), at<&save_lanes>(0x1001a600, "Traffic::save_lanes"), at<&load_waiting>(0x1001a740, "Traffic::load_waiting"), at<&save_waiting>(0x1001a7a0, "Traffic::save_waiting"),
    at<static_cast<bool (*)(Traffic*, Logic*)>(&step)>(0x1001ac60, "Traffic::step"), at<&stop_traffic>(0x1001ad80, "Traffic::stop"), at<&send_car>(0x1001adc0, "Traffic::send_car"), at<&add_lane>(0x1001b140, "Traffic::add_lane"),
};
constexpr port::Binding kBuildings[] = {
    at<static_cast<bool (*)(Bank*, Thing*)>(&admits)>(0x100043b0, "Bank::admits"), at<&blow_up_safe>(0x10004410, "Building::blow_up_safe"), at<&can_be_burgled>(0x10004a90, "Building::can_be_burgled"),
    at<static_cast<bool (*)(Building*, Thing*)>(&admits)>(0x10004ab0, "Building::admits"), at<&set_kind_of_building>(0x10004c00, "Building::set_kind"), at<static_cast<void (*)(Building*)>(&cover_ground)>(0x10004c10, "Building::cover_ground"),
    at<&remember_attacker>(0x10004d60, "Building::remember_attacker"), at<static_cast<void (*)(Building*, int32_t)>(&set_picture)>(0x10004d80, "Building::set_picture"),
    at<static_cast<void (*)(Building*, uint8_t)>(&set_direction)>(0x10004dd0, "Building::set_direction"), at<&set_grade>(0x10004df0, "Unit::set_weapon"),
    at<static_cast<void (*)(Building*, int32_t)>(&make_info)>(0x10004e00, "Building::make_info"), at<static_cast<bool (*)(Building*)>(&step)>(0x10004e80, "Building::step"),
    at<static_cast<bool (*)(Building*, float)>(&hurt)>(0x10005190, "Building::hurt"), at<&kick_open>(0x100051e0, "Building::kick_open"), at<static_cast<int32_t (*)(Building*)>(&take_money)>(0x10005230, "Building::take_money"),
    at<&money_in>(0x10005240, "Building::money"), at<&add_money>(0x10005250, "Building::add_money"), at<&take_attacker>(0x10005260, "Building::take_attacker"),
    at<static_cast<void (*)(Building*, Unit*)>(&take_in)>(0x10005280, "Building::take_in"), at<static_cast<void (*)(Building*, Unit*)>(&let_out)>(0x100052c0, "Building::let_out"),
    at<&describe_as<kDopeHouse>>(0x10005520, "DopeHouse::describe"), at<static_cast<void (*)(DopeHouse*, Leader*, int32_t, Player*)>(&sell_dope)>(0x10005540, "DopeHouse::sell(leader)"),
    at<static_cast<void (*)(DopeHouse*, Unit*, Player*)>(&sell_dope)>(0x100055b0, "DopeHouse::sell"), at<static_cast<int32_t (*)(DopeHouse*)>(&take_money)>(0x10005620, "DopeHouse::take_money"),
    at<static_cast<void (*)(Warehouse*, int32_t)>(&make_info)>(0x10005820, "Warehouse::make_info"), at<&describe_as<kStore>>(0x100058d0, "Warehouse::describe"),
    at<&hand_dope_to_leader>(0x100058f0, "Warehouse::hand_out_dope(leader)"), at<&from_store<static_cast<void (*)(Warehouse*, Unit*)>(&hand_out_dope)>>(0x10005970, "Warehouse::hand_out_dope"),
    at<&from_store<&hand_out_weapon>>(0x10005a00, "Warehouse::hand_out_weapon"), at<&from_store<&hand_out_ammo>>(0x10005b20, "Warehouse::hand_out_ammo"), at<static_cast<void (*)(Warehouse*)>(&die)>(0x10005c00, "Warehouse::die"),
    at<static_cast<void (*)(Pub*, int32_t)>(&make_info)>(0x10006380, "Pub::make_info"), at<&describe_pub>(0x10006400, "Pub::describe"), at<static_cast<void (*)(Pub*, Unit*)>(&take_in)>(0x10006420, "Pub::take_in"),
    at<static_cast<bool (*)(Pub*, Thing*)>(&admits)>(0x100064c0, "Pub::admits"), at<&add_waiting_man>(0x10006590, "Pub::add_waiting"), at<&waiting_men>(0x100065a0, "Pub::waiting"),
    at<static_cast<void (*)(Pub*, int32_t, Player*)>(&hire)>(0x100065c0, "Pub::hire"), at<static_cast<void (*)(Pub*)>(&after_loading)>(0x10006660, "Pub::after_loading"),
    at<static_cast<void (*)(Pub*, int32_t, Player*)>(&give_beer)>(0x100066a0, "Pub::give_beer"), at<static_cast<int32_t (*)(Pub*)>(&take_money)>(0x10006800, "Pub::take_money"),
    at<&describe_sex_shop>(0x10006d40, "SexShop::describe"), at<&sell_whore>(0x10006d60, "SexShop::sell_whore"), at<&sell_pleasure>(0x10006e20, "SexShop::sell_pleasure"), at<&admits_customers>(0x10006e90, "Building::admits_customers"),
    at<static_cast<int32_t (*)(SexShop*)>(&take_money)>(0x10006ed0, "SexShop::take_money"), at<&answer_about<true>>(0x10006fd0, "SuitHangout::admits"), at<&describe_hangout>(0x100071a0, "SuitHangout::describe"),
    at<&hire_suit>(0x100071c0, "SuitHangout::hire"), at<&save_tech>(0x10007530, "WeaponShop::save_tech"), at<&load_tech>(0x100075b0, "WeaponShop::load_tech"), at<&describe_as<kWeaponShop>>(0x10007750, "WeaponShop::describe"),
    at<&sell_weapon>(0x10007770, "WeaponShop::sell"), at<&sell_ammo>(0x10007850, "WeaponShop::sell_ammo"), at<&set_tech>(0x100079b0, "WeaponShop::set_tech"),
    at<static_cast<int32_t (*)(WeaponShop*)>(&take_money)>(0x100079e0, "WeaponShop::take_money"),
    at<&dress>(0x10013530, "Chick::dress"), at<&set_employer>(0x100177a0, "Suit::set_employer"), at<&begin_job>(0x100174f0, "Suit::begin_job"),
};
constexpr port::Binding kVehicles[] = {
    at<&set_driver_only>(0x1001a140, "Vehicle::set_driver"), at<&drive_on>(0x1001a150, "Vehicle::drive_on"), at<&driven>(0x1001a190, "DriverPart::vehicle"),
    at<static_cast<void (*)(DriverPart*, Vehicle*)>(&take)>(0x1001a1a0, "DriverPart::take"), at<&is_driving>(0x1001a1d0, "DriverPart::is_driving"),
    at<static_cast<void (*)(BusDriver*)>(&step)>(0x1001c9a0, "BusDriver::step"), at<static_cast<void (*)(BusDriver*, Vehicle*)>(&take)>(0x1001cae0, "BusDriver::take"), at<&way_is_free>(0x1001cb00, "BusDriver::way_is_free"),
    at<&after_loading_driver>(0x1001ccf0, "BusDriver::after_loading"), at<&set_mode>(0x1001c980, "BusDriver::set_mode"),
    at<&set_kind_of_car>(0x1001dca0, "Car::set_kind"), at<&cover_ground_of_car>(0x1001dee0, "Car::cover_ground"), at<&save_car>(0x1001dd20, "Car::save"), at<&load_car>(0x1001dd40, "Car::load"), at<&make_vehicle_record>(0x1001ddd0, "Car::make_info"), at<&open_doors>(0x1001ebb0, "Car::open_doors"),
    at<&close_doors>(0x1001eba0, "Car::close_doors"), at<&may_leave_car>(0x1001ebc0, "Car::may_leave"), at<&car_admits>(0x1001ec20, "Car::admits"), at<&enter_car>(0x1001ec90, "Car::enter"), at<&leave_car>(0x1001ece0, "Car::leave"),
    at<static_cast<bool (*)(ContainerThing*)>(&step)>(0x1001edb0, "Car::step"), at<&describe_car>(0x1001ee80, "Car::describe"), at<&begin_car_move>(0x1001eec0, "Car::begin"),
    at<static_cast<int32_t (*)(Car*, int32_t)>(&drive)>(0x1001ef10, "Car::drive"), at<&set_driver>(0x1001f130, "Car::set_driver"), at<&push_car>(0x1001f170, "Car::push"), at<&after_loading_car>(0x1001f1a0, "Car::after_loading"),
    at<&strength_of_car>(0x1001f340, "Car::strength"), at<&load_train>(0x1001f5b0, "Train::load"), at<&make_vehicle_record>(0x1001f5f0, "Train::make_info"), at<&step_train>(0x1001f680, "Train::step"),
    at<static_cast<int32_t (*)(Train*, int32_t)>(&drive)>(0x1001f7b0, "Train::drive"), at<&depart>(0x1001f500, "Train::depart"), at<&add_passenger>(0x1001f560, "Train::add_passenger"), at<&start_again>(0x1001fb30, "TrainConductor::start_again"),
    at<static_cast<void (*)(TrainConductor*)>(&step)>(0x1001fb40, "TrainConductor::step"), at<static_cast<void (*)(DriverPart*, Vehicle*)>(&take)>(0x1001fbf0, "TrainConductor::take"),
    at<&driver_number>(0x1001fb10, "BusDriver::number"), at<&set_driver_member<&ThingInfo::x>>(0x1001fc00, "BusDriver::set_x"), at<&set_driver_member<&ThingInfo::y>>(0x1001fc10, "BusDriver::set_y"),
    at<&set_driver_member<&ThingInfo::z>>(0x1001fc20, "BusDriver::set_z"), at<&set_driver_direction>(0x1001fc30, "BusDriver::set_direction"),
    at<&enter_police_bus>(0x1001fc50, "PoliceBus::enter"), at<&police_bus_admits>(0x1001fcc0, "PoliceBus::admits"), at<&load_police_bus>(0x1001fd10, "PoliceBus::load"), at<&step_driver>(0x10015040, "InnocentDriver::drive"),
};
constexpr port::Binding kSimulation[] = {
    at<static_cast<bool (*)(Logic*)>(&start)>(0x1004d9f0, "Logic::start"), at<&clear>(0x1004df80, "Logic::clear"), at<&clear>(0x1004e110, "Logic::release"), at<static_cast<bool (*)(Logic*, void*)>(&after_loading)>(0x1004e130, "Logic::after_loading"), at<static_cast<bool (*)(Logic*)>(&step)>(0x1004e440, "Logic::step"),
    at<&forget_sight>(0x10064000, "Brain::forget_sight"), at<&load_names>(0x1004ca80, "Logic::load_names"), at<&save_names>(0x1004ca10, "Logic::save_names"), at<&load_propagators>(0x1004cce0, "Logic::load_propagators"),
    at<&save_propagators>(0x1004cc50, "Logic::save_propagators"), at<&load_checkmarks>(0x1004cdf0, "Logic::load_checkmarks"), at<&save_checkmarks>(0x1004cec0, "Logic::save_checkmarks"), at<&load_soon>(0x1004dbb0, "Logic::load_soon"),
    at<&save_soon>(0x1004dc70, "Logic::save_soon"), at<&load_map>(0x10028090, "Map::load"), at<&save_map>(0x10028120, "Map::save"), at<static_cast<void (*)(Map*)>(&release)>(0x10028250, "Map::release"), at<&release_sector>(0x100293b0, "ThingSector::release"),
    at<&save_world, Cdecl>(0x1005a170, "LogicSave"), at<&load_world, Cdecl>(0x1005a1e0, "LogicLoad"), at<&begin_world, Cdecl>(0x1005a2f0, "LogicStart"), at<&end_world, Cdecl>(0x1005a370, "LogicStop"), at<&compute, Cdecl>(0x1005a490, "LogicCompute"),
};
} // namespace

std::span<const port::Binding> object_bindings() {
    static const std::vector<port::Binding> all = [] {
        std::vector<port::Binding> v;
        for (const std::span<const port::Binding> part : {std::span<const port::Binding>(kCreation), std::span<const port::Binding>(kThings), std::span<const port::Binding>(kBuildings), std::span<const port::Binding>(kVehicles),
                 std::span<const port::Binding>(kSimulation)})
            v.insert(v.end(), part.begin(), part.end());
        return v;
    }();
    return all;
}
} // namespace hgn::logic
