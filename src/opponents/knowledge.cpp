#include "opponents/knowledge.h"
#include "opponents/command.h"
#include "opponents/master_mind.h"

namespace hgn::opponents {
namespace {
void construct_thing(KnownThing* t, addr table, ThingInfo* info) {
    base::construct_xiii_object(base::kProgram, t);
    begin(t, table);
    set(t->info, info);
}
} // namespace
void KnownThing::construct(ThingInfo* i) { construct_thing(this, kTable, i); }
void KnownContainer::construct(ThingInfo* i) { construct_thing(this, kTable, i); }
void KnownBuilding::construct(ThingInfo* i) { construct_thing(this, kTable, i); }
void KnownVehicle::construct(ThingInfo* i) {
    construct_thing(this, kTable, i);
    parked_in = {};
}
void KnownUnit::construct(ThingInfo* i) {
    construct_thing(this, kTable, i);
    command = {};
    crew = {};
}
KnownSector* KnownThing::sector() {
    const int32_t at_y = y();
    return master_mind()->sector_at(x(), at_y);
}
uint8_t KnownThing::sector_number() {
    const KnownSector* const s = sector();
    return s ? s->number() : 0;
}
Task* KnownUnit::task() const { return command ? command->task.get() : nullptr; }

int32_t KnownContainer::people() const { return static_cast<const logic::ContainerInfo&>(*info).contents.count; }
int32_t KnownContainer::person(int32_t i) const { return static_cast<const logic::ContainerInfo&>(*info).content(i); }
bool KnownContainer::contains(const KnownThing* t) const {
    for (int32_t i = 0; i < people(); ++i) if (person(i) == t->number()) return true;
    return false;
}

KnownUnit* as_unit(KnownThing* t) { return static_cast<KnownUnit*>(guest::ptr<KnownThing>(base::part_of_class(t, KnownUnit::kType))); }
KnownBuilding* as_building(KnownThing* t) { return static_cast<KnownBuilding*>(guest::ptr<KnownThing>(base::part_of_class(t, KnownBuilding::kType))); }
KnownVehicle* as_vehicle(KnownThing* t) { return static_cast<KnownVehicle*>(guest::ptr<KnownThing>(base::part_of_class(t, KnownVehicle::kType))); }
KnownContainer* as_container(KnownThing* t) { return static_cast<KnownContainer*>(guest::ptr<KnownThing>(base::part_of_class(t, KnownContainer::kType))); }

void KnownSector::construct(Sector* s, int32_t at_x, int32_t at_y) {
    base::construct_xiii_object(base::kProgram, this);
    begin(this, kTable);
    set(sector, s);
    x = at_x;
    y = at_y;
    set(buildings, static_cast<Pointers<KnownBuilding>*>(create_array(original::kCompareThings)));
    set(vehicles, static_cast<Pointers<KnownVehicle>*>(create_array(original::kCompareVehicles)));
    trouble = 0;
    bricks = {};
}
void KnownSector::on_free() {
    delete_array(buildings.get());
    delete_array(vehicles.get());
}
void KnownSector::add_vehicle(KnownVehicle* v) {
    vehicles->append(v);
    set(v->parked_in, this);
}
void KnownSector::remove_vehicle(KnownVehicle* v) {
    if (v->parked_in.get() != this) return;
    v->parked_in = {};
    // A fault of the original: "=" instead of "==" makes it forget all vehicles of the sector, not only this one.
    for (int32_t i = 0; i < vehicles->count; ++i)
        do {
            set(vehicles->begin()[i], v);
            vehicles->erase(i);
        } while (i < vehicles->count);
}
int32_t KnownSector::border_with(const KnownSector* other) const {
    SectorBorder* const b = border_between(sector.get(), other->sector.get());
    return b ? number_of(b) : -1;
}

void Criminal::construct() {
    base::construct_xiii_node(base::kProgram, this);
    begin(this, kTable);
    crime = 0;
}
} // namespace hgn::opponents
