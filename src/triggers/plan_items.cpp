#include "triggers/plan.h"
#include <cstdio>

namespace hgn::triggers {
using original::call;

void Event::on_free() {
    base::destroy_object(next.get());
    next = {};
}
void Event::describe(char* text) const { std::sprintf(text, "%3d: LogicPlanItem", time); }
void Event::print() const { base::debug("time={}\n", time); }
void Event::list_properties() { PropertyList::of_editor().add("time", time); }
// Every class takes the places it knows and hands the rest on, counted from 0 again. A negative result: done.
int32_t Event::set_property(int32_t place, const char* text) {
    if (place == 0) {
        Logic* const l = logic::world();
        remove(l, this);
        time = uint32_t(to_number(text));
        insert(l, this, time - l->time);
    }
    return place - 1;
}

void EnterEvent::construct(int32_t t, int32_t c) {
    Event::construct();
    begin(this, kTable);
    thing = t;
    container = c;
}
void EnterEvent::execute(Logic* l) { call<void(Logic*, int32_t, int32_t)>(0x1004ec80, l, thing, container); }
void EnterEvent::describe(char* text) const { std::sprintf(text, "%3d: enter msg", time); }
void EnterEvent::print() const { base::debug("entermsg "); Event::print(); }

void PickLockEvent::construct(int32_t t, int32_t b) {
    Event::construct();
    begin(this, kTable);
    building = b;
    thief = t;
}
void PickLockEvent::execute(Logic* l) { call<void(Logic*, int32_t, int32_t)>(0x10050b20, l, building, thief); }
void PickLockEvent::describe(char* text) const { std::sprintf(text, "%3d: pick lock", time); }

void GoreEvent::construct(int32_t at_x, int32_t at_y, int32_t s, int32_t k) {
    Event::construct();
    begin(this, kTable);
    x = at_x;
    y = at_y;
    size = s;
    kind = k;
}
void GoreEvent::execute(Logic* l) { call<void(Logic*, int32_t, int32_t, int32_t, int32_t)>(0x1004eaa0, l, x, y, size, kind); }
void GoreEvent::describe(char* text) const { std::sprintf(text, "%3d: gore msg", time); }

namespace {
logic::Weapon* find_weapon(int32_t number) { return call<logic::Weapon*(logic::WeaponTable*, int32_t)>(0x1002b390, logic::world()->weapons.get(), number); }
int32_t weapon_number(const logic::Weapon* w) { return call<int32_t(logic::WeaponTable*, const logic::Weapon*)>(0x1002b450, logic::world()->weapons.get(), w); }
void weapon_from_number(Ptr<logic::Weapon>& weapon) { weapon.value = guest::to_guest(find_weapon(int32_t(weapon.value))); }
} // namespace
void WeaponUseEvent::construct(logic::Weapon* w, int32_t u, int32_t at_x, int32_t at_y) {
    Event::construct();
    begin(this, kTable);
    x = at_x;
    y = at_y;
    unit = u;
    weapon.value = guest::to_guest(w);
}
void WeaponUseEvent::execute(Logic* l) { call<void(Logic*, logic::Weapon*, int32_t, int32_t, int32_t)>(0x1004f520, l, weapon.get(), unit, x, y); }
void WeaponUseEvent::describe(char* text) const { std::sprintf(text, "%3d: weapon exe", time); }
void WeaponUseEvent::print() const { base::debug("weaponexe "); Event::print(); }
void WeaponUseEvent::after_load() { weapon_from_number(weapon); }
bool WeaponUseEvent::read_weapon(Stream* s) { return s->read_integer(&weapon); }
bool WeaponUseEvent::write_weapon(Stream* s) const { return s->write_integer(uint32_t(weapon_number(weapon.get()))); }

void ImpactEvent::construct(logic::Weapon* w, int32_t u, int32_t at_x, int32_t at_y, int32_t begun) {
    Event::construct();
    begin(this, kTable);
    x = at_x;
    y = at_y;
    unit = u;
    begin_time = begun;
    weapon.value = guest::to_guest(w);
}
void ImpactEvent::execute(Logic* l) { call<void(Logic*, logic::Weapon*, int32_t, int32_t, int32_t)>(0x1004f670, l, weapon.get(), unit, x, y); }
void ImpactEvent::describe(char* text) const { std::sprintf(text, "%3d: weapon imp", time); }
void ImpactEvent::print() const { base::debug("weaponimpact "); Event::print(); }
void ImpactEvent::after_load() { weapon_from_number(weapon); }
bool ImpactEvent::read_weapon(Stream* s) { return s->read_integer(&weapon); }
bool ImpactEvent::write_weapon(Stream* s) const { return s->write_integer(uint32_t(weapon_number(weapon.get()))); }

void HurtEvent::construct(int32_t t, float health, float consciousness, int32_t x, int32_t y, int32_t a) {
    Event::construct();
    begin(this, kTable);
    thing = t;
    attacker = a;
    health_damage = health;
    consciousness_damage = consciousness;
    from_x = x;
    from_y = y;
}
void HurtEvent::execute(Logic* l) {
    call<void(Logic*, int32_t, float, float, int32_t, int32_t, int32_t)>(0x1004fba0, l, thing, health_damage, consciousness_damage, from_x, from_y, attacker);
}
void HurtEvent::describe(char* text) const { std::sprintf(text, "%3d: hurt thing", time); }
void HurtEvent::print() const { base::debug("hurtdelay "); Event::print(); }

void GameOverEvent::construct(int32_t p) {
    Event::construct();
    begin(this, kTable);
    player = p;
}
void GameOverEvent::execute(Logic* l) { end_mission(l, player, true, this); }
void GameOverEvent::describe(char* text) const { std::sprintf(text, "%3d: game over", time); }

void ShowResultEvent::construct(int32_t p, bool w) {
    Event::construct();
    begin(this, kTable);
    player = p;
    won = w;
}
void ShowResultEvent::execute(Logic* l) {
    const Player* const p = l->player(player);
    if (p) announce_result(l, player, won, static_cast<Numbers*>(p->params.get())); // the original crashes without the player
}
void ShowResultEvent::describe(char* text) const { std::sprintf(text, "%3d: notify game over", time); }

void SetHeightEvent::construct(int32_t t, int32_t height) {
    Event::construct();
    begin(this, kTable);
    thing = t;
    z = height;
}
// Things below the ground are not on the map.
void SetHeightEvent::execute(Logic* l) {
    Thing* const t = l->thing(thing);
    if (!t) return;
    if (z == 0) {
        t->set_z(0);
        put_on_map(l, t);
    } else {
        remove_from_map(l, t);
        t->set_z(z);
    }
}
void SetHeightEvent::describe(char* text) const { std::sprintf(text, "%3d: warp z", time); }

void TechLevelEvent::construct() {
    Event::construct();
    begin(this, kTable);
    level = 3;
}
void TechLevelEvent::execute(Logic* l) {
    guest::ref<int32_t>(original::at(original::kTechLevel)) = level;
    for (int32_t i = l->thing_count - 1; i > 0; --i)
        if (void* const shop = logic::cast(l->thing(i), logic::Class::WeaponShop)) call<void(void*, int32_t)>(0x100079b0, shop, level);
}
void TechLevelEvent::describe(char* text) const { std::sprintf(text, "%3d: tech level", time); }
void TechLevelEvent::list_properties() {
    Event::list_properties();
    PropertyList::of_editor().add("lvl", level);
}
int32_t TechLevelEvent::set_property(int32_t place, const char* text) {
    place = Event::set_property(place, text);
    if (place == 0) level = to_number(text);
    return place - 1;
}
} // namespace hgn::triggers
