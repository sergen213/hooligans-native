// How units turn a plan into smaller ones and take over new plans (HLUnit, Police, MEUnit).
#include "logic/units.h"
#include "logic/ways.h"
#include "logic/world.h"

namespace hgn::logic {
namespace {
const Sectors* sectors() { return static_cast<const Sectors*>(things_map()->strategy->sectors.get()); }
bool is_driving(Unit* u) {
    DriverPart* const d = u->driver();
    return d && d->is_driving();
}
int32_t tear_gas_range() { return things_world()->weapons->tear_gas->attack_range; }
Thing* target_of(const Plan& p) { return things_world()->thing(p.target); }
} // namespace

bool plan_way(Unit* u, int32_t from_x, int32_t from_y, int32_t to_x, int32_t to_y, Plan* p, int32_t range) {
    PathFinder* const finder = things_map()->finder.get();
    const bool driving = is_driving(u);
    WayPoint* const start = driving ? finder->find_road(from_x, from_y, to_x, to_y)
        : range == 0                ? finder->find(from_x, from_y, to_x, to_y)
                                    : finder->find_into_range(from_x, from_y, to_x, to_y, range, Action(p->action) == Action::AttackShoot);
    if (!start || !start->next) return false;
    if (!is_driving(u)) {                         // there and back
        WayPoint* w = start;
        for (; w->next && !w->in_reach; w = w->next.get()) w->straighten(sectors());
        for (w = w->previous.get(); w; w = w->previous.get()) w->straighten(sectors());
    }
    const PlanKind& kind = Action(p->action) == Action::Patrol ? plans::kPatrol : Action(p->action) == Action::BringIn ? plans::kBringIn : plans::kGoto;
    for (const WayPoint* w = start->next.get(); w && w->next && !w->in_reach; w = w->next.get()) {
        Plan* const part = make_plan(kind, w->x, w->y, p->motivation, p->fast);
        part->expandable = false;
        add_sub_plan(p, part);
    }
    return true;
}

namespace {
// Marks the plan as worked out when there is a way.
bool go_there(Unit* u, Plan& p, int32_t x, int32_t y, int32_t range = 0) {
    if (!plan_way(u, u->info->x, u->info->y, x, y, &p, range)) return false;
    p.expandable = false;
    return true;
}
} // namespace

bool expand_plan(Unit* u) {
    u->frustration = 0;
    Plan& p = u->plan.current();
    if (!p.expandable) return true;
    switch (Action(p.action)) {
    case Action::Goto: return go_there(u, p, p.target, p.detail);
    case Action::GotoThing: case Action::Enter: case Action::Burgle: {
        Thing* const t = target_of(p);
        if (!t) return true;
        const int32_t x = t->entrance_x(), y = t->entrance_y();
        return go_there(u, p, x, y);
    }
    case Action::Leave:
        if (p.target == 0 && u->inside) p.target = u->inside->info->number;
        return true;
    case Action::RunAway:                         // first to the edge of the map, then one cell further
        add_first_sub_plan(&u->plan, make_plan(plans::kGoto, p.target, p.detail, 2, true));
        u->rethink();
        if (p.target == 0) p.target = -1;
        else if (p.detail == 0) p.detail = -1;
        else {
            ++p.target;
            ++p.detail;
        }
        p.expandable = false;
        return true;
    case Action::Cancel: case Action::Spawn: case Action::Arrested: case Action::Jailed: case Action::Ambient: return true;
    default: return false;
    }
}
bool expand_police_plan(Police* u) {
    if (expand_plan(u)) return true;
    Plan& p = u->plan.current();
    if (!p.expandable) return true;
    switch (Action(p.action)) {
    case Action::Patrol: case Action::Cordon: case Action::BringIn: return go_there(u, p, p.target, p.detail);
    case Action::Attack: case Action::InvestigateAlarm: case Action::InvestigateUnit: case Action::Assistance: case Action::Arrest: {
        const Thing* const t = target_of(p);
        return !t || go_there(u, p, t->info->x, t->info->y);
    }
    case Action::AttackShoot:                     // into the range of the tear gas
        if (const Thing* const t = target_of(p)) return go_there(u, p, t->info->x, t->info->y, tear_gas_range());
        return go_there(u, p, p.target, p.detail, tear_gas_range());
    case Action::TearGas: return go_there(u, p, p.target, p.detail, tear_gas_range());
    case Action::StandBy: case Action::Charge: return true;
    default: return false;
    }
}
bool expand_riot_plan(RiotOfficer* u) {
    Plan& p = u->plan.current();
    // Fault of the original: it crashes when the officer still counts as driver but is not in the van any more (mission 6). Such an officer
    // walks here, like one without a van.
    if (Action(p.action) == Action::Enter && u->driver_part.is_driving() && u->inside) {
        if (Thing* const t = target_of(p)) {
            const int32_t from_x = u->info->x, from_y = u->info->y, x = t->entrance_x(), y = t->entrance_y();
            const bool found = plan_way(u, from_x, from_y, x, y, &p, 0);
            add_sub_plan(&p, make_plan(plans::kLeave, u->inside->info->number, 0, p.motivation, p.fast));
            add_sub_plan(&p, make_plan(plans::kGotoThing, p.target, 0, p.motivation, p.fast));
            if (found) p.expandable = false;
        }
    }
    return expand_police_plan(u);
}

void take_plan(Unit* u, Plan* p) {
    ThingInfo& info = *u->info;
    Plan& old = u->plan.current();
    if (Action(old.action) == Action::Out) {      // goes on being unconscious first
        delete_parts(&old);
        add_plan(u, p);
        return;
    }
    if (Action(old.action) == Action::RunAway) return;
    if ((info.status & status::kArrested) && Action(p->action) != Action::Jailed) return;
    if (Action(p->action) == Action::Arrested) {
        u->become_prisoner();
        add_sub_plan(&u->plan, p);
        return;
    }
    if (Action(p->action) == Action::RunAway) {
        UnitInfo& unit = u->unit();
        unit.anger = unit.carefulness = 0;
        unit.fear = unit.consciousness = unit.stamina = 1;
        delete_parts(&u->plan);
        info.status |= status::kNewPlan;
        add_sub_plan(&u->plan, p);
        u->rethink();
        return;
    }
    if (constexpr int32_t kWalking = 1; move_number(info.action.get()) == kWalking) { // stops first
        Move* const stand = u->move_at(0);
        u->begin(stand);
        const port::Temporary<MoveStep> step;
        fill_step(*step, u, stand);
        notify::action(things_world(), info.number, &*step);
        const int32_t duration = stand->duration(info.picture, info.direction & 7);
        port::virtual_call<void>(&u->brain, 2, duration & 0xff);
    }
    if (!(info.status & status::kAwake) || !(info.status & status::kAlive) || (info.status & status::kOutOfPlay)) return;
    const float loyalty = u->unit().loyalty;
    delete_parts(&u->plan);
    info.status |= status::kNewPlan;
    u->already_there = false;
    if (same_number(p->motivation, 0)) p->motivation = loyalty;
    add_sub_plan(&u->plan, p);
    Logic* const l = things_world();
    constexpr int32_t kSpawned = 1, kYes = 3, kNo = 4; // what the unit says
    if (Action(p->action) == Action::Spawn) show_sign(l, u, kSpawned, 0);
    else if (u->rethink()) {
        show_sign(l, u, kYes, p->action);
        u->remember(p->copy());
    } else {
        show_sign(l, u, kNo, p->action);
        u->give_up(p);
    }
    u->info->status &= ~status::kNewPlan;
}
} // namespace hgn::logic
