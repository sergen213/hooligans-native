#include "opponents/proposition.h"
#include "opponents/situation.h"

namespace hgn::opponents {
void Proposition::construct_as(addr table) {
    base::construct_xiii_node(base::kProgram, this);
    begin(this, Proposition::kTable);
    priority = 0;
    task = {};
    ply = 0;
    cached_key = 0;
    objective = {};
    set_id(0);
    begin(this, table);
}
Proposition* Proposition::copy() {
    Proposition* const p = blank_copy();
    p->priority = priority;
    p->ply = ply;
    p->cached_key = cached_key;
    p->objective = objective;
    p->task = task;
    return p;
}
int32_t Proposition::known_key() {
    if (!cached_key) cached_key = key();
    return cached_key;
}
Task* Proposition::own_task() {
    if (!task) set(task, create<Task>());
    return task.get();
}
Situation* Proposition::Own::play(Proposition* p, Situation* from, Crew* crew) {
    auto* const next = allocate<Situation>();
    next->construct_child(from);
    from->append(next);
    auto* const after = allocate<Crew>();
    after->construct_copy(crew);
    after->take_proposition(p);
    after->objective = p->objective;
    after->take_path(nullptr);
    next->replace_moved_crew(crew, after);
    p->set_ply(from->ply);
    return next;
}
} // namespace hgn::opponents
