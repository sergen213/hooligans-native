#include "logic/things.h"
#include "logic/info.h"
#include "logic/world.h"
#include <string_view>

namespace hgn::logic {
Move* begin(Thing* t, int32_t move) {
    Move* const m = t->move_at(move);
    t->begin(m);
    return m;
}
void announce(Thing* t, Move* m) {
    const int32_t number = t->info->number;
    const port::Temporary<MoveStep> step;
    notify::action(things_world(), number, fill_step(*step, t, m));
}
void begin_action(Thing* t, Move* m) {
    ThingInfo& info = *t->info;
    info.step = 0;
    info.action = {guest::to_guest(m)};
    if (uint8_t(m->duration(info.picture, info.direction)) == 1) info.step = -1; // stands still for ever
}
void make_info(Thing* t, int32_t move) {
    t->info = {guest::to_guest(make_thing_info())};
    begin(t, move);
}
void release(Thing* t) { base::destroy_object(t->info.get()); }

bool begins_with(std::string_view name, std::string_view small_letters) {
    const auto same = [](char a, char b) { return (a >= 'A' && a <= 'Z' ? char(a + 32) : a) == b; };
    return name.size() >= small_letters.size() && std::equal(small_letters.begin(), small_letters.end(), name.begin(), [&](char b, char a) { return same(a, b); });
}
void after_loading(Thing* t) {
    ThingInfo& info = *t->info;
    info.action = {guest::to_guest(t->move_at(int32_t(info.action.value)))}; // the record has the number of the move
    const std::string_view name = picture_name(world(), info.picture);
    if (begins_with(name, "scen")) info.status |= status::kAnimated;
    if (begins_with(name, "obst")) {
        info.status |= status::kAnimated;
        if (begins_with(name, "obst78")) {
            const char kind = name.size() > 6 ? name[6] : 0;
            if (kind >= '2' && kind <= '4') info.status |= status::kExplosive;
            else info.status &= ~status::kExplosive;
        }
    }
    constexpr int32_t kBricks = 14;
    if (begins_with(name, "brick")) info.building_kind = kBricks;
}
bool step(Thing* t) {
    ThingInfo& info = *t->info;
    if (info.step != -1) ++info.step;
    if (!(info.status & status::kAlive)) return false;
    if (!(info.health > 0)) {                     // a mission has a thing whose health is no number: it dies as well
        t->die();
        return false;
    }
    if (!(info.status & status::kAnimated)) return true;
    constexpr int32_t kStand = 0, kMoveALittle = 14;
    const int32_t action = move_number(info.action.get());
    if (action == kMoveALittle) {
        if (info.step >= uint8_t(static_cast<Move*>(info.action.get())->duration(0, 0))) announce(t, begin(t, kStand));
    } else if (action == kStand && random().fraction() > 0.9985f) announce(t, begin(t, kMoveALittle));
    return true;
}
bool hurt(Thing* t, float health) {
    ThingInfo& info = *t->info;
    if (!(info.health > 0)) return false;
    info.health = float(info.health - (1.0 - info.armour) * health);
    if (info.health > 0) return false;
    t->die();
    return true;
}
void die(Thing* t) {
    ThingInfo& info = *t->info;
    info.health = 0;
    info.status &= ~status::kAlive;
    constexpr int32_t kWrecked = 1;               // a move that units, cars and buildings with a table of their own do not have here
    Move* const wrecked = static_cast<Move*>((*move_table(MoveTable::Things))[kWrecked]);
    if (t->move_at(kWrecked) == wrecked) {
        t->begin(wrecked);
        announce(t, wrecked);
    }
    unregister_thing(things_world(), t);
}

// ---- things with people inside --------------------------------------------------------------------------
void release(ContainerThing* c) {
    while (c->people->count > 0) c->people->remove(c->people->at(c->people->count - 1)); // they stay in the world
    base::destroy_object(c->people.get());
    base::destroy_object(c->info.get());
}
void after_loading(ContainerThing* c) {
    after_loading(static_cast<Thing*>(c));
    const int32_t count = c->inside().contents.count;
    for (int32_t i = 0; i < count; ++i) {
        Unit* const u = as<Unit>(things_world()->thing(c->inside().content(i)));
        if (!u) continue;                         // the original crashes here
        c->people->append(u);
        c->waits.append(0);
        set_inside(u, c);
    }
}
void make_info(ContainerThing* c, int32_t move) {
    c->info = {guest::to_guest(make_container_info())};
    begin(c, move);
}
void take_in(ContainerThing* c, Unit* u) {
    c->people->append(u);
    c->waits.append(0);
    c->inside().contents.append(u->info->number);
    set_inside(u, c);
}
void let_out(ContainerThing* c, Unit* u) {
    if (c->people.get() != u->list.get()) return;
    c->waits.erase(c->people->index_of(u));
    c->people->remove(u);
    remove_content(&c->inside(), u->info->number);
    set_inside(u, nullptr);
}
Thing* occupant(const ContainerThing* c, int32_t i) { return i >= 0 && i < c->people->count ? static_cast<Thing*>(c->people->at(i)) : nullptr; }
int32_t occupant_number(const ContainerThing* c, int32_t i) { return i >= 0 && i < c->people->count ? c->inside().content(i) : 0; }
} // namespace hgn::logic
