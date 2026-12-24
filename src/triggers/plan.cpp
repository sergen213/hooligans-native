#include "triggers/plan.h"
#include "base/rtti.h"
#include "triggers/custom_trigger.h"
#include "triggers/victory.h"

namespace hgn::triggers {
namespace {
constexpr uint32_t kSoon = Logic::kSoon;
constexpr uint32_t kFirstTrains = 99'999'999;     // trains of mission 1 are planned for this step and later; the tutorial starts them

Event* first_of(const Ptr<logic::EventItem>& list) { return static_cast<Event*>(list.get()); }
// The original's links are walked as "address of the pointer to the event".
template <class Visit> void for_each_list(Logic* l, Visit visit) {
    for (Ptr<logic::EventItem>& list : l->soon) visit(&list);
    visit(&l->later);
}
void plan_result(Logic* l, int32_t player, bool won) {
    constexpr uint32_t kWait = 60;                // steps from the decision to the last page
    insert(l, create<ShowResultEvent>(player, won), kWait);
}
// Sorted by time among the events that are more than 30 steps away.
void insert_late(Logic* l, Event* e) {
    Ptr<logic::EventItem>& list = l->later;
    if (!list) { list.value = guest::to_guest(e); return; }
    Ptr<logic::EventItem>* place = &list;
    if (list->time <= e->time) {
        place = &list->next;
        while (*place && (*place)->time < e->time) place = &(*place)->next;
    }
    e->next = *place;
    place->value = guest::to_guest(e);
}
} // namespace

void insert(Logic* l, Event* e, uint32_t steps) {
    e->time = l->time + steps;
    if (steps == 0) {
        e->run(l);
        if (const uint32_t again = e->repeat_after()) insert(l, e, again);
        else e->delete_this();
        return;
    }
    if (steps < kSoon) {
        Ptr<logic::EventItem>& list = l->soon[e->time % kSoon];
        e->next = list;
        list.value = guest::to_guest(e);
    } else insert_late(l, e);
    if (e->counts_down()) logic::announce_countdown(l);
}
void remove(Logic* l, Event* e) {
    if (!e) return;
    Ptr<logic::EventItem>* place = int32_t(e->time - l->time) < int32_t(kSoon) ? &l->soon[e->time % kSoon] : &l->later;
    while (*place && place->get() != e) place = &(*place)->next;
    if (!*place) return;
    *place = e->next;
    e->next = {};
}
Object* find_trigger(Logic* l, int32_t id) {
    Object* found = nullptr;
    for_each_list(l, [&](const Ptr<logic::EventItem>* list) {
        for (logic::EventItem* e = list->get(); e && !found; e = e->next.get())
            if (auto* const t = base::object_cast<CustomTrigger>(e); t && t->id == id) found = t;
    });
    return found;
}
void run_due_events(Logic* l) {
    const uint32_t now = l->time, today = now % kSoon;
    Event* e = first_of(l->soon[today]);
    while (e) {
        e->run(l);
        Event* const next = e->following();
        if (const uint32_t again = e->repeat_after()) {
            e->next = {};
            insert(l, e, again);
        } else {
            if (e->counts_down()) logic::announce_countdown(l);
            e->delete_this();
        }
        l->soon[today].value = guest::to_guest(next);
        e = next;
    }
    l->soon[today] = {};
    if (today != kSoon - 1) return;
    while ((e = first_of(l->later)) && e->is_due(l->time, kSoon)) { // the next 30 steps
        Event* const next = e->following();
        insert(l, e, e->time - l->time);
        l->later.value = guest::to_guest(next);
    }
}

void end_mission(Logic* l, int32_t player, bool won, Event* cause) {
    constexpr int32_t kLost = logic::outcome::kLost, kWon = logic::outcome::kWon, kOpen = logic::outcome::kOpen;
    Player* const decided = l->player(player);
    if (!decided) return;                         // the original crashes
    if (won) {
        decided->set(Param::Outcome, kWon);
        logic::celebrate(l, player);
        cancel_all_but(l, cause);
        plan_result(l, player, true);
        for (int32_t i = 1; Player* const p = l->player(i); ++i) {
            if (p->param(Param::Outcome) != kOpen) continue;
            p->set(Param::Outcome, kLost);
            plan_result(l, i, false);
        }
        return;
    }
    decided->set(Param::Outcome, kLost);
    if (l->with_goals) plan_result(l, player, false);
    int32_t left = 0;
    for (int32_t i = 1; const Player* const p = l->player(i); ++i) left += p->param(Param::Outcome) == kOpen;
    if (left >= 2) return;
    cancel_all_but(l, cause);
    for (int32_t i = 1; Player* const p = l->player(i); ++i) {
        const bool last = p->param(Param::Outcome) == kOpen;
        if (last) {
            p->set(Param::Outcome, kWon);
            logic::celebrate(l, i);
        }
        plan_result(l, i, last);
    }
}
void end_mission_later(Logic* l, int32_t player, bool, uint32_t steps, Event* cause) {
    for_each_list(l, [&](Ptr<logic::EventItem>* place) {
        while (*place) {
            Event* const test = base::object_cast<GameOverTrigger>(first_of(*place));
            if (!test || test == cause) { place = &(*place)->next; continue; }
            *place = test->next;
            test->next = {};
            base::destroy_object(test);
        }
    });
    insert(l, create<GameOverEvent>(player), steps);
}
void cancel_all_but(Logic* l, Event* kept) {
    for_each_list(l, [&](Ptr<logic::EventItem>* place) {
        Event* e = first_of(*place);
        while (e) {
            Event* const next = e->following();
            if (e == kept || base::object_cast<SetHeightEvent>(e)) {
                place->value = guest::to_guest(e);
                place = &e->next;
            } else {
                e->next = {};
                base::destroy_object(e);
            }
            e = next;
        }
        *place = {};
    });
}

void delete_trigger(Event* e) {
    if (!e) return;
    remove(logic::world(), e);
    base::destroy_object(e);
}
void insert_trigger(Event* e) { if (e) insert(logic::world(), e, e->time - logic::world()->time); }
void remove_trigger(Event* e) { remove(logic::world(), e); }
int32_t plan_size() { return kSoon; }
void plan_first_trains_now() {
    Logic* const l = logic::world();
    if (l->time >= kFirstTrains - 29) return;
    Event* next;
    for (Event* e = first_of(l->later); e; e = next) {
        next = e->following();
        if (e->time <= kFirstTrains) continue;
        remove(l, e);
        const uint32_t steps = e->time - kFirstTrains;
        e->time = l->time + steps;
        insert(l, e, steps);
    }
    logic::announce_countdown(l);
}
} // namespace hgn::triggers
