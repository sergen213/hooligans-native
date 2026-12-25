#include "opponents/listeners.h"

namespace hgn::opponents {
namespace { constexpr int32_t kMoney = 1; }       // logic::Param
void Listener::construct_as(addr table, const char* text) {
    base::construct_xiii_node(base::kProgram, this);
    begin(this, Listener::kTable);
    Own::set_name(this, "listener");
    begin(this, table);
    Own::set_name(this, text);
}
void TaskListener::noticed(int32_t player, int32_t unit, Event e, int32_t who) {
    for (const Bot* b = first_of<Bot>(bots.get()); b; b = next_of(b)) {
        if (b->id != player) continue;
        KnownUnit* const u = b->mind->unit(unit);
        if (u) {
            if (Task* const t = u->task()) t->notice(u, e, who);
            continue;
        }
        for (int32_t i = 0; Task* const t = b->tasks && i < b->tasks->count ? static_cast<Task*>(b->tasks->at(i)) : nullptr; ++i) t->notice(nullptr, e, unit);
    }
}
void TaskListener::param_changed(int32_t player, int32_t param, int32_t value) {
    if (param != kMoney) return;
    for (Bot* b = first_of<Bot>(bots.get()); b; b = next_of(b)) if (b->id == player) b->money = value;
}
void TaskListener::make_place(Task* t) {
    Numbers* const people = t->assignment.get();
    if (!people) return;                          // the original crashes
    for (int32_t i = 0; i < people->count; ++i) {
        KnownUnit* const u = master_mind()->unit((*people)[i]);
        if (!u) people->erase(i--);
        else if (Task* const before = u->task()) before->dismiss(u);
    }
}
void TaskListener::task_ordered(int32_t player, const char* text) {
    for (Bot* b = first_of<Bot>(bots.get()); b; b = next_of(b)) {
        if (b->id != player) continue;
        Task* const t = task_from_text(text);
        if (!t) continue;
        make_place(t);
        b->add(t);
    }
}
void KnowledgeListener::map_changed(KnowledgeMap* m) {
    mind->watch(m);
    for (Bot* b = first_of<Bot>(bots.get()); b; b = next_of(b)) b->mind = mind;
}
void KnowledgeListener::param_changed(int32_t player, int32_t param, int32_t value) {
    if (param == kMoney && player >= 0 && player < kPlayers) master_mind()->money[player] = value;
}
void KnowledgeListener::objective_ordered(int32_t number, int32_t place, const char* value) {
    if (number < 0) master_mind()->command_police(-number, place, value);
    else master_mind()->command_objective(number, place, value);
}
} // namespace hgn::opponents
