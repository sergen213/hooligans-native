// The map, what is known about things, and the crews.
#include "opponents/listeners.h"
#include "opponents/bind.h"

namespace hgn::opponents {
namespace {
template <class T, class Holder, Ptr<T> Holder::* Place> bool read_part(Holder* to, Stream* s) {
    (to->*Place).value = guest::to_guest(base::load_object(base::kProgram, s, nullptr));
    return true;
}
template <class T, class Holder, Ptr<T> Holder::* Place> bool write_part(const Holder* from, Stream* s) {
    return base::save_object(base::kProgram, reinterpret_cast<Object*>((from->*Place).get()), s, 0);
}
template <class T, Ptr<T> Sectors::* Place> constexpr Binding reads(addr where, const char* name) { return function<&read_part<T, Sectors, Place>>(where, name); }
template <class T, Ptr<T> Sectors::* Place> constexpr Binding writes(addr where, const char* name) { return function<&write_part<T, Sectors, Place>>(where, name); }
KnowledgeMap* create_map() { return construct_map(allocate<KnowledgeMap>()); }
void end_array(base::Array* a) { a->reserve(0, 4); }

// Values of a crew that records contain.
template <auto Member> struct Value;
template <class T, T Crew::* Member> struct Value<Member> {
    static void set(Crew* c, T v) { c->*Member = v; }
    static float set_float(Crew* c, float v) { return c->*Member = v; }
};
template <auto Member> constexpr Binding setter(addr where, const char* name) { return function<&Value<Member>::set>(where, name); }
template <auto Member> constexpr Binding float_setter(addr where, const char* name) { return function<&Value<Member>::set_float>(where, name); }

int32_t compare_things(const addr* a, const addr* b) { return int32_t(*a - *b) / int32_t(sizeof(KnownThing)); }
int32_t compare_vehicles(const addr* a, const addr* b) { return int32_t(*a - *b) >> 4; }
void put_thing_at(Pointers<KnownThing>* list, int32_t i, const addr* thing) { list->put(i, guest::ptr<KnownThing>(*thing)); }
void own_color(sRGB* c) { *c = {0xff, 0, 0xff}; }

constexpr Binding kBindings[] = {
    // Sectors
    plain<&create_vertex>(0x476b80, "new Vertex"),
    plain<&create_border>(0x476d60, "new SectorBorder"),
    function<&write_left>(0x477280, "SectorBorder::write_left"),
    function<&read_left>(0x4772b0, "SectorBorder::read_left"),
    function<&write_open>(0x477300, "SectorBorder::write_open"),
    function<&read_open>(0x477390, "SectorBorder::read_open"),
    function<&write_border_id>(0x477420, "SectorBorder::write_id"),
    function<&read_border_id>(0x4774c0, "SectorBorder::read_id"),
    function<&write_right>(0x477550, "SectorBorder::write_right"),
    function<&read_right>(0x477580, "SectorBorder::read_right"),
    plain<&create_sector>(0x4775d0, "new Sector"),
    function<&free_sector>(0x4776a0, "Sector::on_free"),
    function<&end_sector>(0x4776d0, "Sector::~Sector"),
    function<&write_sector_borders>(0x477940, "Sector::write_borders"),
    function<&read_sector_borders>(0x4779d0, "Sector::read_borders"),
    function<&skip_sector_paths>(0x477ad0, "Sector::skip_paths"),
    plain<&create_sectors>(0x477b50, "new Sectors"),
    function<&free_sectors>(0x477c50, "Sectors::on_free"),
    reads<logic::Objects<Sector>, &Sectors::sectors>(0x477dc0, "Sectors::read_sectors"),
    writes<logic::Objects<Sector>, &Sectors::sectors>(0x477de0, "Sectors::write_sectors"),
    reads<logic::Objects<SectorBorder>, &Sectors::borders>(0x477e00, "Sectors::read_borders"),
    writes<logic::Objects<SectorBorder>, &Sectors::borders>(0x477e20, "Sectors::write_borders"),
    reads<logic::Objects<Vertex>, &Sectors::vertices>(0x477e40, "Sectors::read_vertices"),
    writes<logic::Objects<Vertex>, &Sectors::vertices>(0x477e60, "Sectors::write_vertices"),
    plain<&create_sector_path>(0x477e80, "new SectorPath"),
    function<&read_path>(0x477fa0, "SectorPath::read"),
    function<&write_path>(0x478030, "SectorPath::write"),
    function<&middle_of>(0x4780b0, "Sector::middle"),
    function<&border_between>(0x4781a0, "Sector::border_with"),
    function<&connect_sectors>(0x4783f0, "Sectors::connect"),
    function<&construct_map>(0x478520, "KnowledgeMap::KnowledgeMap"),
    function<&free_map>(0x478640, "KnowledgeMap::on_free"),
    plain<&create_map>(0x478670, "new KnowledgeMap"),
    function<&read_cells>(0x478820, "KnowledgeMap::read_cells"),
    function<&write_cells>(0x4788a0, "KnowledgeMap::write_cells"),
    function<&read_part<logic::GameObject, KnowledgeMap, &KnowledgeMap::sectors>>(0x478900, "KnowledgeMap::read_sectors"),
    function<&write_part<logic::GameObject, KnowledgeMap, &KnowledgeMap::sectors>>(0x478920, "KnowledgeMap::write_sectors"),
    function<&is_free>(0x478a70, "KnowledgeMap::is_free"),
    // Things
    constructor<&KnownThing::construct>(0x47c410, "KnownThing::KnownThing"),
    method<&KnownThing::own_x>(0x47c430, "KnownThing::x"),
    method<&KnownThing::own_y>(0x47c440, "KnownThing::y"),
    method<&KnownThing::is_destroyed>(0x47c450, "KnownThing::is_gone"),
    constructor<&KnownContainer::construct>(0x47c470, "KnownContainer::KnownContainer"),
    method<&KnownBuilding::is_closed>(0x47c490, "KnownBuilding::is_gone"),
    method<&KnownBuilding::door_x>(0x47c4a0, "KnownBuilding::x"),
    method<&KnownBuilding::door_y>(0x47c4b0, "KnownBuilding::y"),
    plain<&compare_things>(0x47c4c0, "compare_things"),
    function<&end_array>(0x47c4f0, "Things::~Things"),
    function<&put_thing_at>(0x47c540, "Things::put"),
    tool<&own_color>(0x47c570, "KnownUnit::color"),
    method<&KnownUnit::is_out>(0x47c590, "KnownUnit::is_gone"),
    method<&KnownUnit::task>(0x47e840, "KnownUnit::task"),
    method<&KnownThing::sector>(0x4818f0, "KnownThing::sector"),
    method<&KnownThing::sector_number>(0x481910, "KnownThing::sector_number"),
    method<&KnownContainer::people>(0x481950, "KnownContainer::people"),
    method<&KnownContainer::person>(0x481960, "KnownContainer::person"),
    method<&KnownContainer::contains>(0x481990, "KnownContainer::contains"),
    constructor<&KnownSector::construct>(0x481520, "KnownSector::KnownSector"),
    method<&KnownSector::on_free>(0x481650, "KnownSector::on_free"),
    function<&end_array>(0x481690, "Buildings::~Buildings"),
    method<&KnownSector::add_building>(0x4816e0, "KnownSector::add_building"),
    method<&KnownSector::building>(0x481720, "KnownSector::building"),
    method<&KnownSector::add_vehicle>(0x481750, "KnownSector::add_vehicle"),
    method<&KnownSector::remove_vehicle>(0x481790, "KnownSector::remove_vehicle"),
    method<&KnownSector::vehicle>(0x481800, "KnownSector::vehicle"),
    method<&KnownSector::is_beside>(0x481830, "KnownSector::is_beside"),
    method<&KnownSector::border_with>(0x481850, "KnownSector::border_with"),
    plain<&compare_vehicles>(0x481880, "compare_vehicles"),
    function<&end_array>(0x4818a0, "Vehicles::~Vehicles"),
    factory<Criminal>(0x478f80, "new Criminal"),
    method<&Criminal::set_crime>(0x479030, "Criminal::set_crime"),
    // Crews
    factory<CrewAssignment>(0x48a250, "new CrewAssignment"),
    method<&CrewAssignment::team>(0x48a310, "CrewAssignment::team"),
    method<&CrewAssignment::add>(0x48a320, "CrewAssignment::add"),
    method<&CrewAssignment::add_all>(0x48a360, "CrewAssignment::add_all"),
    method<&CrewAssignment::remove>(0x48a3d0, "CrewAssignment::remove"),
    method<&CrewAssignment::update>(0x48a440, "CrewAssignment::update"),
    factory<Crew>(0x47f750, "new Crew"),
    setter<&Crew::team>(0x476e60, "Crew::set_team"),
    setter<&Crew::id>(0x47fa70, "Crew::set_id"),
    setter<&Crew::x>(0x47f870, "Crew::set_x"),
    setter<&Crew::y>(0x47f960, "Crew::set_y"),
    setter<&Crew::sector>(0x4805e0, "Crew::store_sector"),
    setter<&Crew::destination>(0x480670, "Crew::set_destination"),
    setter<&Crew::final_destination>(0x480700, "Crew::set_final_destination"),
    float_setter<&Crew::health>(0x47fb00, "Crew::set_health"),
    float_setter<&Crew::consciousness>(0x47fbf0, "Crew::set_consciousness"),
    float_setter<&Crew::stamina>(0x47fce0, "Crew::set_stamina"),
    float_setter<&Crew::intoxication>(0x47fdd0, "Crew::set_intoxication"),
    float_setter<&Crew::dope>(0x47fe90, "Crew::set_dope"),
    float_setter<&Crew::anger>(0x47ff20, "Crew::set_anger"),
    float_setter<&Crew::fear>(0x480010, "Crew::set_fear"),
    float_setter<&Crew::damage>(0x480100, "Crew::set_damage"),
    float_setter<&Crew::speed>(0x4801f0, "Crew::set_speed"),
    float_setter<&Crew::loyalty>(0x480280, "Crew::set_loyalty"),
    float_setter<&Crew::support>(0x480370, "Crew::set_support"),
    float_setter<&Crew::crime>(0x480400, "Crew::set_crime"),
    setter<&Crew::specials>(0x4804f0, "Crew::set_specials"),
    setter<&Crew::owned>(0x4807c0, "Crew::set_flags"),
    setter<&Crew::fixed>(0x4808b0, "Crew::set_system_flags"),
    constructor<&Crew::construct>(0x4809a0, "Crew::Crew"),
    constructor<&Crew::construct_copy>(0x480a20, "Crew::Crew(copy)"),
    method<&Crew::on_free>(0x480af0, "Crew::on_free"),
    method<&Crew::describe>(0x480bb0, "Crew::describe"),
    method<&Crew::exact_strength>(0x481080, "Crew::strength"),
    method<&Crew::estimate>(0x481090, "Crew::estimate"),
    method<&Crew::take_path>(0x4813f0, "Crew::take_path"),
    method<&Crew::take_proposition>(0x481430, "Crew::take_proposition"),
    method<&Crew::can_reach>(0x481470, "Crew::can_reach"),
    method<&Crew::set_sector>(0x4814f0, "Crew::set_sector"),
};
} // namespace
std::span<const Binding> map_bindings() { return kBindings; }
} // namespace hgn::opponents
