#include "triggers/simulation.h"

namespace hgn::triggers {
using original::call;
using original::call_c;

ObjectList* create_list() { return call<ObjectList*(ObjectList*, int32_t)>(0x100612d0, logic::allocate<ObjectList>(), 1); }

void Car::leave_road() { call<void(Car*)>(0x1001eba0, this); }
Unit* find_unit(const Logic* l, int32_t n) { return logic::as<Unit>(l->thing(n)); }
ContainerThing* find_container(const Logic* l, int32_t n) { return logic::as<ContainerThing>(l->thing(n)); }
ContainerThing* find_building(const Logic* l, int32_t n) { return static_cast<ContainerThing*>(logic::cast(l->thing(n), logic::Class::Building)); }
ContainerThing* find_pub(const Logic* l, int32_t n) { return static_cast<ContainerThing*>(logic::cast(l->thing(n), logic::Class::Pub)); }
Car* find_car(const Logic* l, int32_t n) { return static_cast<Car*>(logic::cast(l->thing(n), logic::Class::Car)); }

int32_t people_in(const ContainerThing* c) { return reinterpret_cast<const int32_t*>(c->people.get())[10]; }
Thing* person_in(ContainerThing* c, int32_t i) { return call<Thing*(ContainerThing*, int32_t)>(0x10026b10, c, i); }
int32_t money_in(const ContainerThing* building) { return static_cast<const logic::BuildingInfo&>(*building->info).money; }
void offer_in_pub(ContainerThing* pub, UnitKind kind) { call<void(ContainerThing*, int32_t)>(0x10006590, pub, int32_t(kind)); }
int32_t offered_in_pub(ContainerThing* pub, UnitKind kind) { return call<uint8_t(ContainerThing*, int32_t)>(0x100065a0, pub, int32_t(kind)); }

Unit* add_unit(Logic* l, int32_t kind, int32_t owner, Thing* into) { return call<Unit*(Logic*, int32_t, int32_t, Thing*)>(0x100510c0, l, kind, owner, into); }
Unit* add_leader(Logic* l, const char* name, int32_t owner, Thing* into) {
    return call<Unit*(Logic*, const char*, int32_t, Thing*)>(0x10050e70, l, name, owner, into);
}
Unit* add_unit_at(Logic* l, int32_t x, int32_t y, int32_t kind, int32_t owner) {
    return call<Unit*(Logic*, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t, int32_t)>(0x10051730, l, x, y, 0, 0, kind, owner, 0);
}
Car* add_car(Logic* l, int32_t x, int32_t y, int32_t direction, int32_t picture, const char* name) {
    Thing* const t = call<Thing*(Logic*, int32_t, int32_t, int32_t, int32_t, int32_t, const char*)>(0x100538a0, l, x, y, 0, direction, picture, name);
    return static_cast<Car*>(logic::cast(t, logic::Class::Car));
}
void make_thing(Logic* l, const char* name, int32_t x, int32_t y, int32_t direction, int32_t owner) {
    call<void(Logic*, const char*, int32_t, int32_t, int32_t, uint32_t, int32_t)>(0x10051ea0, l, name, x, y, 0, uint8_t(direction), owner);
}
int32_t picture_number(Logic* l, const char* name) { return call<int32_t(Logic*, const char*)>(0x10051d80, l, name); }
logic::TrainConductor* add_conductor(Logic* l) {
    auto* const conductor = call<logic::TrainConductor*(void*)>(0x1001fa10, logic::allocate<logic::TrainConductor>());
    Unit* const person = &conductor->unit;
    port::virtual_call<void>(person, 76, 0);
    const auto number = int32_t(logic::free_number(l));
    person->info->number = number;
    call<void(Thing*, int32_t)>(0x10061170, person, number); // the same number for its place in the tree
    logic::register_thing(l, person);
    remove_from_map(l, person);
    return conductor;
}
void stop_traffic(Logic* l, int32_t direction) { call<void(Logic*, int32_t)>(0x10055ce0, l, direction); }

Plan* plan_from_text(const char* text) {
    const auto simple = [](const logic::PlanKind& kind) { return logic::make_plan(kind, 0, 0, 1.0f, false); };
    switch (text ? *text : 0) {
    case 'a': return simple(logic::plans::kAttack);
    case 'e': return simple(logic::plans::kEnter);
    case 'g': return simple(logic::plans::kGoto);
    case 'h': return simple(logic::plans::kHold);
    case 'l': return simple(logic::plans::kLoot);
    case 's': return simple(logic::plans::kAttackShoot);
    case 'x': return simple(logic::plans::kLeave);
    default: return nullptr;
    }
}
void give_plans(Unit* u, Plan* first) {
    if (!first) return;
    u->set_plan(first->copy());
    for (Plan* p = first->next.get(); p; p = p->next.get()) logic::add_plan(u, p->copy());
}

namespace {
void* sectors(Logic* l) { return guest::ptr(reinterpret_cast<const addr*>(l->map->strategy.get())[5]); }
} // namespace
void put_on_map(Logic* l, Thing* t) { call<void(logic::Map*, Thing*)>(0x100284a0, l->map.get(), t); }
void remove_from_map(Logic* l, Thing* t) { call<void(logic::Map*, Thing*)>(0x10028680, l->map.get(), t); }
bool list_sector(Logic* l, int32_t sector, Numbers& things) {
    void* const s = call<void*(void*, int32_t)>(0x10065bf0, sectors(l), sector);
    if (s) call<void(void*, Numbers*)>(0x100658a0, s, &things);
    return s;
}
void list_sector_or_none(Logic* l, int32_t sector, Numbers& things) { call<void(logic::Map*, int32_t, Numbers*)>(0x10028450, l->map.get(), sector, &things); }
int32_t sector_at(Logic* l, int32_t x, int32_t y) { return call<uint8_t(Object*, int32_t, int32_t)>(0x100661a0, l->map->strategy.get(), x, y); }
int32_t number_at(Logic* l, int32_t x, int32_t y) { return call<int32_t(Object*, int32_t, int32_t)>(0x10066150, l->map->strategy.get(), x, y); }
void open_border(Logic* l, int32_t border, bool passable) {
    void* const b = call<void*(void*, int32_t)>(0x10065bd0, sectors(l), border);
    if (b) call<void(void*, int32_t)>(0x10065ab0, b, passable);
}

void show_message(Logic* l, int32_t number) { logic::notify::sign(l, kHuman, 0, 20, number); }
void announce_result(Logic* l, int32_t player, bool won, Numbers* params) { call<void(Logic*, int32_t, int32_t, Numbers*)>(0x1004ef70, l, player, won, params); }
int32_t random_up_to(int32_t most) { return call_c<int32_t(int32_t)>(0x10062ba0, most); }
} // namespace hgn::triggers
