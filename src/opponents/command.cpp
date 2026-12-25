#include "opponents/command.h"
#include "opponents/master_mind.h"

namespace hgn::opponents {
namespace {
constexpr bool kAtOnce = false, kThen = true, kWalk = false, kRun = true;
OrderPackage* to_place(const Command* c, OrderKind kind, int32_t x, int32_t y, bool later, bool fast) { return logic::pack_place_order(kind, c->bot->id, x, y, later, fast); }
OrderPackage* to_thing(const Command* c, OrderKind kind, const KnownThing* t, bool later, bool fast) { return logic::pack_target_order(kind, c->bot->id, t->number(), later, fast); }

// The status that marks prisoners keeps policemen from orders as well.
bool takes_orders(const KnownUnit* u) { return !(u->info->status & status::kArrested) || (u->kind() != 5 && u->kind() != 6); }
bool is_inside(const KnownUnit* u) { return u->info->status & status::kInside; }

PlaceCommand* construct_place(PlaceCommand* c, addr table, Bot* b, Task* t, OrderKind kind, int32_t x, int32_t y, bool fast) {
    c->construct(table, b, t);
    c->place_x = x;
    c->place_y = y;
    set(c->order, to_place(c, kind, x, y, kAtOnce, fast));
    return c;
}
// People who are inside of something can follow this one: they leave, and then they go.
PlaceCommand* construct_go(PlaceCommand* c, addr table, Bot* b, Task* t, int32_t x, int32_t y) {
    construct_place(c, table, b, t, OrderKind::Goto, x, y, kWalk);
    set(c->order_inside, to_place(c, OrderKind::Goto, x, y, kThen, kRun));
    return c;
}
ThingCommand* construct_with(ThingCommand* c, addr table, Bot* b, Task* t, OrderKind kind, KnownThing* thing, bool fast) {
    c->construct(table, b, t);
    set(c->thing, thing);
    set(c->order, to_thing(c, kind, thing, kAtOnce, fast));
    return c;
}
ThingCommand* construct_fight(ThingCommand* c, addr table, Bot* b, Task* t, KnownThing* thing) {
    construct_with(c, table, b, t, OrderKind::Attack, thing, kRun);
    set(c->order_inside, to_thing(c, OrderKind::Attack, thing, kThen, kRun));
    return c;
}
} // namespace

void Command::construct(addr table, Bot* b, Task* t) {
    base::construct_xiii_object(base::kProgram, this);
    begin(this, table);
    set(bot, b);
    set(task, t);
    order = order_inside = {};
    leave_first = true;
    set(units, create_objects<KnownUnit>(false));
}
void Command::on_free() {
    logic::delete_package(order.get());           // a fault of the original: the second order is forgotten
    order = {};
    for (int32_t i = 0; i < size(); ++i) if (unit(i)) unit(i)->command = {};
    list_of(units.get()).clear();
    destroy(units);
}
void Command::select(int32_t unit, bool in_addition) { bot->order_and_delete(logic::pack_selection(bot->id, unit, in_addition, true)); }
void Command::leave_container(KnownUnit* u) {
    if (const KnownContainer* const c = master_mind()->container_of(u))
        bot->order_and_delete(logic::pack_target_order(OrderKind::Leave, bot->id, c->number(), kAtOnce, kWalk));
}
void Command::issue() {
    if (!order) return;
    const bool with_leaving = leave_first && order_inside;
    bool outside = false, inside = false;
    select(0, false);
    for (int32_t i = 0; i < size(); ++i) {
        const KnownUnit* const u = unit(i);
        if (!takes_orders(u)) continue;
        if (with_leaving && is_inside(u)) inside = true;
        else {
            select(u->number(), true);
            outside = true;
        }
    }
    if (!with_leaving || outside) bot->order(order.get());
    if (inside) for (int32_t i = 0; i < size(); ++i) {
        KnownUnit* const u = unit(i);
        if (!takes_orders(u) || !is_inside(u)) continue;
        select(u->number(), false);
        leave_container(u);
        bot->order(order_inside.get());
    }
}
void Command::add(KnownUnit* u, bool give_order) {
    if (u->command.get() == this) return;
    if (u->command) u->command->remove(u);
    list_of(units.get()).append(u);
    set(u->command, this);
    if (!give_order || !takes_orders(u) || !order) return;
    select(u->number(), false);
    if (is_inside(u) && leave_first && order_inside) if (const KnownContainer* const c = master_mind()->container_of(u)) {
        logic::pack_target_order(OrderKind::Leave, bot->id, c->number(), kAtOnce, kWalk); // a fault of the original: made, but not given
        bot->order(order_inside.get());
        return;
    }
    bot->order(order.get());
}
void Command::remove(KnownUnit* u) {
    list_of(units.get()).erase_all(u);
    u->command = {};
}
void Command::release_all() {
    for (int32_t i = 0; i < size(); ++i) if (unit(i)) unit(i)->command = {};
    list_of(units.get()).clear();
}

SectorCommand* construct_go_to_sector(SectorCommand* c, Bot* b, Task* t, KnownSector* s) {
    construct_go(c, 0x50283c, b, t, s->x, s->y);
    set(c->sector, s);
    return c;
}
PlaceCommand* construct_drive_to_sector(PlaceCommand* c, Bot* b, Task* t, const KnownSector* s) {
    construct_go(c, 0x5029a4, b, t, s->x, s->y);
    c->leave_first = false;
    return c;
}
PlaceCommand* construct_go_to(PlaceCommand* c, Bot* b, Task* t, int32_t x, int32_t y) { return construct_go(c, 0x5028b4, b, t, x, y); }
Command* construct_stop(Command* c, Bot* b, Task* t) {
    c->construct(0x502a1c, b, t);
    return c;
}
PlaceCommand* construct_run(PlaceCommand* c, Bot* b, Task* t, int32_t x, int32_t y) { return construct_place(c, 0x502a94, b, t, OrderKind::Goto, x, y, kRun); }
PlaceCommand* construct_patrol(PlaceCommand* c, Bot* b, Task* t, int32_t x, int32_t y) { return construct_place(c, 0x502b0c, b, t, OrderKind::Patrol, x, y, kWalk); }
BorderCommand* construct_go_to_border(BorderCommand* c, Bot* b, Task* t, SectorBorder* border) {
    c->construct(0x502b84, b, t);
    set(c->border, border);
    border->middle(&c->place_x, &c->place_y, sectors_of(b->mind->map.get()));
    set(c->order, to_place(c, OrderKind::Goto, c->place_x, c->place_y, kAtOnce, kWalk));
    return c;
}
ApproachCommand* construct_approach(ApproachCommand* c, Bot* b, Task* t, KnownThing* thing) {
    c->construct(0x502bfc, b, t);
    c->place_x = c->place_y = 0;
    set(c->thing, thing);
    set(c->order, to_thing(c, OrderKind::GotoThing, thing, kAtOnce, kWalk));
    return c;
}
PlaceCommand* construct_cordon(PlaceCommand* c, Bot* b, Task* t, int32_t x, int32_t y) { return construct_place(c, 0x502c74, b, t, OrderKind::Cordon, x, y, kWalk); }
FleeCommand* construct_flee(FleeCommand* c, Bot* b, Task* t, int32_t x, int32_t y) {
    c->construct(0x502cec, b, t);
    c->place_x = c->place_y = 0;
    c->to_x = x;
    c->to_y = y;
    set(c->order, to_place(c, OrderKind::Goto, x, y, kAtOnce, kRun));
    return c;
}
ThingCommand* construct_attack(ThingCommand* c, Bot* b, Task* t, KnownThing* thing) { return construct_fight(c, 0x502d64, b, t, thing); }
ThingCommand* construct_attack_vehicle(ThingCommand* c, Bot* b, Task* t, KnownThing* thing) { return construct_fight(c, 0x50337c, b, t, thing); }
ThingCommand* construct_throw_brick(ThingCommand* c, Bot* b, Task* t, KnownThing* thing) { return construct_with(c, 0x502ddc, b, t, OrderKind::ThrowBrick, thing, kRun); }
ThingCommand* construct_shoot(ThingCommand* c, Bot* b, Task* t, KnownThing* thing) { return construct_with(c, 0x502e54, b, t, OrderKind::AttackShoot, thing, kRun); }
ArrestCommand* construct_arrest(ArrestCommand* c, Bot* b, Task* t, KnownThing* thing, KnownThing* prison) {
    c->construct(0x502ecc, b, t);
    set(c->thing, thing);
    set(c->prison, prison);
    const auto order = [&](bool later) { return to_place(c, OrderKind::Arrest, thing->number(), prison->number(), later, kRun); };
    set(c->order, order(kAtOnce));
    set(c->order_inside, order(kThen));
    return c;
}
ThingCommand* construct_destroy(ThingCommand* c, Bot* b, Task* t, KnownThing* thing) { return construct_with(c, 0x502f44, b, t, OrderKind::Attack, thing, kRun); }
ThingCommand* construct_bomb(ThingCommand* c, Bot* b, Task* t, KnownThing* thing) {
    c->construct(0x502fbc, b, t);
    set(c->thing, thing);
    const int32_t y = thing->y();
    set(c->order, to_place(c, OrderKind::Bomb, thing->x(), y, kAtOnce, kWalk));
    return c;
}
ThingCommand* construct_throw_molotov(ThingCommand* c, Bot* b, Task* t, KnownThing* thing) { return construct_with(c, 0x503034, b, t, OrderKind::ThrowMolotov, thing, kRun); }
ThingCommand* construct_loot(ThingCommand* c, Bot* b, Task* t, KnownThing* thing) { return construct_with(c, 0x5030ac, b, t, OrderKind::Loot, thing, kWalk); }
ThingCommand* construct_enter(ThingCommand* c, Bot* b, Task* t, KnownThing* thing) { return construct_with(c, 0x503124, b, t, OrderKind::Enter, thing, kWalk); }
ThingCommand* construct_leave(ThingCommand* c, Bot* b, Task* t, KnownThing* thing) { return construct_with(c, 0x50319c, b, t, OrderKind::Leave, thing, kWalk); }
ThingCommand* construct_burgle(ThingCommand* c, Bot* b, Task* t, KnownThing* thing) { return construct_with(c, 0x503214, b, t, OrderKind::Burgle, thing, kWalk); }
ThingCommand* construct_enter_vehicle(ThingCommand* c, Bot* b, Task* t, KnownThing* thing) { return construct_with(c, 0x50328c, b, t, OrderKind::Enter, thing, kWalk); }
ThingCommand* construct_leave_vehicle(ThingCommand* c, Bot* b, Task* t, KnownThing* thing) { return construct_with(c, 0x503304, b, t, OrderKind::Leave, thing, kWalk); }
PushCommand* construct_push(PushCommand* c, Bot* b, Task* t, KnownThing* thing, int32_t direction) {
    c->construct(0x5033f4, b, t);
    set(c->thing, thing);
    c->direction = direction;
    set(c->order, to_place(c, OrderKind::Baricade, thing->number(), direction, kAtOnce, kWalk));
    return c;
}
ThingCommand* construct_throw_from_pile(ThingCommand* c, Bot* b, Task* t, KnownThing* thing) { return construct_with(c, 0x50346c, b, t, OrderKind::ThrowTurret, thing, kWalk); }
Command* construct_chant(Command* c, Bot* b, Task* t) {
    c->construct(0x5034e4, b, t);
    set(c->order, logic::pack_order(OrderKind::Chant, b->id, kAtOnce, kWalk));
    return c;
}
Command* construct_gas(Command* c, Bot* b, Task* t, int32_t x, int32_t y) {
    c->construct(0x50355c, b, t);
    set(c->order, to_place(c, OrderKind::TearGas, x, y, kAtOnce, kRun));
    return c;
}
} // namespace hgn::opponents
