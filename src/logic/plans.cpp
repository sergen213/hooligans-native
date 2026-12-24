#include "logic/plans.h"
#include "logic/units.h"

namespace hgn::logic {
// ---- making ---------------------------------------------------------------------------------------------
Plan* construct(Plan* p) { return construct(p, 0, 0, 0, false); }
Plan* construct(Plan* p, int32_t target, int32_t detail, float motivation, bool fast) {
    p->table = table(Table::Plan);
    p->references = {};
    p->parent = p->next = p->child = {};
    p->action = int32_t(Action::None);
    p->target = target;
    p->detail = detail;
    p->motivation = motivation;
    p->fast = fast;
    p->expandable = true;
    return p;
}
Plan* make_plan(const PlanKind& k) { return make_plan(k, 0, 0, 0, false); }
Plan* make_plan(const PlanKind& k, int32_t target, int32_t detail, float motivation, bool fast) {
    Plan* const p = construct(allocate<Plan>(k.bytes), target, detail, motivation, fast);
    p->table = table(k.table);
    p->action = int32_t(k.action);
    if (k.bytes == sizeof(CountedPlan)) static_cast<CountedPlan*>(p)->steps = k.extra;
    if (k.bytes == sizeof(PlanBaricade)) static_cast<PlanBaricade*>(p)->down = k.extra != 0;
    return p;
}
Plan* copy_plan(const PlanKind& k, const Plan* from) {
    Plan* const p = make_plan(k);
    copy_task(from, p);
    if (k.bytes == sizeof(CountedPlan)) static_cast<CountedPlan*>(p)->steps = static_cast<const CountedPlan*>(from)->steps;
    if (k.bytes == sizeof(PlanBaricade)) static_cast<PlanBaricade*>(p)->down = static_cast<const PlanBaricade*>(from)->down;
    return p;
}
void copy_task(const Plan* from, Plan* to) {
    to->action = from->action;
    to->motivation = from->motivation;
    to->target = from->target;
    to->detail = from->detail;
    to->fast = from->fast;
}
bool same_task(const Plan* a, const Plan* b) { return a->action == b->action && a->target == b->target && a->detail == b->detail; }

// ---- the tree -------------------------------------------------------------------------------------------
namespace {
Ptr<Plan> pointer(Plan* p) { return {guest::to_guest(p)}; }
}
Plan& Plan::current() {
    Plan* p = this;
    while (p->child) p = p->child.get();
    return *p;
}
void set_parent(Plan* first, Plan* parent) {
    for (Plan* p = first; p; p = p->next.get()) p->parent = pointer(parent);
}
void put_last(Plan* p, Plan* added) {
    while (p->next) p = p->next.get();
    p->next = pointer(added);
    added->parent = p->parent;
}
void put_behind(Plan* p, Plan* added) {
    added->next = p->next;
    p->next = pointer(added);
    added->parent = p->parent;
}
void add_sub_plan(Plan* p, Plan* added) {
    if (p->child) put_last(p->child.get(), added);
    else {
        p->child = pointer(added);
        added->parent = pointer(p);
    }
}
void add_first_sub_plan(Plan* p, Plan* added) {
    added->parent = pointer(p);
    if (Plan* const old = p->child.get()) {
        if (added->next) put_last(added->next.get(), old); // a whole row is put in front
        else {
            added->next = p->child;
            old->parent = pointer(p);
        }
    }
    p->child = pointer(added);
}
void delete_parts(Plan* p) {
    for (Ptr<Plan>* const part : {&p->child, &p->next}) {
        if (*part) (*part)->delete_this();
        *part = {};
    }
}
void end_sub_plan(Plan* p) {
    if (p->parent) p->parent->child = p->next;
    p->next = p->parent = p->child = {};
}
void count_down(CountedPlan* p) { if (p->steps > 0) --p->steps; }
void add_plan(Unit* u, Plan* p) {                 // a plan that is not accepted is never given back, as in the original
    if (u->info->status & (status::kOutOfPlay | status::kArrested)) return;
    p->motivation = u->unit().loyalty;
    add_sub_plan(&u->plan, p);
    if (p == &u->plan.current()) u->rethink();
}

// ---- carrying out ---------------------------------------------------------------------------------------
namespace {
// Most plans are functions of the unit's virtual table, which a class of units replaces by its own way of doing it.
template <class... A> int32_t act(void* unit, uint32_t slot, A... args) { return port::virtual_call<int32_t>(unit, slot, args...); }
int32_t at_target(Plan* p, void* unit, uint32_t slot) { return unit ? act(unit, slot, p->motivation, p->target, int32_t(p->fast)) : kNoMove; }
int32_t at_place(Plan* p, void* unit, uint32_t slot) { return unit ? act(unit, slot, p->motivation, p->target, p->detail, int32_t(p->fast)) : kNoMove; }
// Plans of one class only.
using AtTarget = port::Original<int32_t(void*, float, int32_t, int32_t)>;
using AtPlace = port::Original<int32_t(void*, float, int32_t, int32_t, int32_t)>;
int32_t at_target(Plan* p, void* unit, const AtTarget& f) { return unit ? f(unit, p->motivation, p->target, p->fast) : kNoMove; }
int32_t at_place(Plan* p, void* unit, const AtPlace& f) { return unit ? f(unit, p->motivation, p->target, p->detail, p->fast) : kNoMove; }
} // namespace
int32_t stand(Plan*, Unit*) { return 0; }
int32_t berserk(Plan*, Unit*) { return kNoMove; }
int32_t ambient(Plan*, Unit* u) { return act(u, 124); }
int32_t shop(Plan* p, Unit* u) { return act(u, 125, p->target); }
int32_t fuck_off(Plan* p, Unit* u) { return act(u, 121, p->motivation, p->target, p->detail); }
int32_t go(Plan* p, Unit* u) { return act(u, 109, p->motivation, p->target, p->detail, int32_t(p->fast), static_cast<CountedPlan*>(p)->steps); }
int32_t patrol(Plan* p, Unit* u) { return act(u, 119, p->motivation, p->target, p->detail, int32_t(p->fast), static_cast<CountedPlan*>(p)->steps); }
int32_t run_away(Plan* p, Unit* u) { return act(u, 126, p->target, p->detail); }
int32_t loot_inside(Plan* p, Unit* u) { return act(u, 118, p->motivation, p->target); }
int32_t go_to_thing(Plan* p, Unit* u) { return at_target(p, u, 110); }
int32_t flee(Plan* p, Unit* u) { return at_target(p, u, 111); }
int32_t enter(Plan* p, Unit* u) { return at_target(p, u, 112); }
int32_t loot(Plan* p, Unit* u) { return at_target(p, u, 113); }
int32_t leave(Plan* p, Unit* u) { return at_target(p, u, 114); }
int32_t attack(Plan* p, Unit* u) { return at_target(p, u, 115); }
int32_t pick_up_brick(Plan* p, Unit* u) { return at_target(p, u, 120); }
int32_t jailed(Plan* p, Unit* u) { return at_target(p, u, 123); }
int32_t throw_brick(Plan* p, Unit* u) { return at_place(p, u, 117); }
int32_t get_dope(Plan* p, Unit* u) { return at_target(p, as<HardCore>(u), 160); }
int32_t throw_turret(Plan* p, Unit* u) { return at_target(p, as<HardCore>(u), 161); }
int32_t investigate_alarm(Plan* p, Unit* u) { return at_target(p, as<Police>(u), 151); }
int32_t investigate_unit(Plan* p, Unit* u) { return at_target(p, as<Police>(u), 152); }
int32_t assist(Plan* p, Unit* u) { return at_target(p, as<Police>(u), 153); } // riot police are police as well
int32_t bring_in(Plan* p, Unit* u) { return at_place(p, as<Police>(u), 154); }
int32_t cordon(Plan* p, Unit* u) { return at_place(p, as<RiotOfficer>(u), 164); }
int32_t stand_by(Plan* p, Unit* u) { return at_place(p, as<RiotOfficer>(u), 165); }
int32_t charge(Plan* p, Unit* u) { return at_place(p, as<RiotOfficer>(u), 166); }
int32_t tear_gas(Plan* p, Unit* u) { return at_place(p, as<RiotOfficer>(u), 167); }
int32_t arrest(Plan* p, Unit* u) {                // others are arrested
    Police* const officer = as<Police>(u);
    return officer ? at_place(p, officer, 149) : at_target(p, u, 122);
}
int32_t spawn(Plan* p, Unit* u) {                 // out of the building where the unit was made
    Thing* const building = u->container();
    return building ? act(u, 114, p->motivation, u->container()->info->number, int32_t(p->fast)) : kNoMove;
}
int32_t attack_shoot(Plan* p, Unit* u) {
    static constexpr AtTarget by_leader{"logix", 0x10015810}, by_shop_owner{"logix", 0x10016b00};
    if (Leader* const l = as<Leader>(u)) return at_target(p, l, by_leader);
    if (ShopOwner* const s = as<ShopOwner>(u)) return at_target(p, s, by_shop_owner);
    return at_target(p, as<Police>(u), 150);
}
int32_t bomb(Plan* p, Unit* u) { return at_place(p, as<Suit>(u), AtPlace{"logix", 0x100172f0}); }
int32_t burgle(Plan* p, Unit* u) { return at_target(p, as<Rat>(u), AtTarget{"logix", 0x10015bc0}); }
int32_t hijack(Plan* p, Unit* u) { return at_target(p, as<Biker>(u), AtTarget{"logix", 0x10011c20}); }
int32_t throw_molotov(Plan* p, Unit* u) { return at_target(p, as<Hooligan>(u), AtTarget{"logix", 0x100146c0}); }
int32_t throw_molotov_place(Plan* p, Unit* u) { return at_place(p, as<Hooligan>(u), AtPlace{"logix", 0x10014760}); }
int32_t baricade(Plan* p, Unit* u) {
    static constexpr port::Original<int32_t(Bulch*, float, int32_t, int32_t, int32_t, int32_t)> put{"logix", 0x10012810};
    Bulch* const b = as<Bulch>(u);
    return b ? put(b, p->motivation, p->target, p->detail, p->fast, static_cast<PlanBaricade*>(p)->down) : kNoMove;
}
int32_t rave(Plan* p, Unit* u) {
    static constexpr port::Original<int32_t(Raver*, float)> dance{"logix", 0x10016130};
    Raver* const r = as<Raver>(u);
    return r ? dance(r, p->motivation) : kNoMove;
}
int32_t join_rave(Plan* p, Unit* u) {
    static constexpr port::Original<int32_t(Raver*, float, int32_t)> join{"logix", 0x100160a0};
    Raver* const r = as<Raver>(u);
    return r ? join(r, p->motivation, p->target) : kNoMove;
}
int32_t flirt(Plan* p, Unit* u) {
    static constexpr port::Original<int32_t(Chick*, float, int32_t)> smile{"logix", 0x100132d0};
    Chick* const c = as<Chick>(u);
    return c ? smile(c, p->motivation, p->target) : kNoMove;
}
int32_t chant(Plan* p, Unit* u) { return static_cast<CountedPlan*>(p)->steps == 0 ? kNoMove : act(u, 116, p->motivation); }
int32_t walk_out(Plan* p, Unit* u) {              // lies down, then stays there
    constexpr int32_t kLieDown = 15, kLie = 18;
    if (static_cast<CountedPlan*>(p)->steps < 0) return kNoMove;
    const int32_t move = move_number(u->info->action.get());
    if (move != kLie && move != kLieDown) return kLieDown;
    // The original counts in the current plan, which is this one, without a look at its kind.
    --static_cast<CountedPlan&>(u->plan.current()).steps;
    return kLie;
}
} // namespace hgn::logic
