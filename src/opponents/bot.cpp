#include "opponents/master_mind.h"

namespace hgn::opponents {
void Bot::construct() {
    base::construct_xiii_node(base::kProgram, this);
    begin(this, kTable);
    accept = 0;
    reserved_34 = 0;
    mind = {};
    money = 0;
    set(tasks, base::construct_xiii_list(base::kProgram, allocate<NodeList>()));
}
void Bot::order(const OrderPackage* p) {
    if (!accept) {
        base::debug("(BOT) Nobody accepts the orders\n");
        return;
    }
    port::Original<void(OrderPackage*)>::call(accept, port::Convention::Cdecl, logic::copy_package(p));
}
void Bot::order_and_delete(OrderPackage* p) {
    order(p);
    logic::delete_package(p);
}
Task* Bot::add(Task* t) {
    tasks->append(t);
    set(t->bot, this);
    return t;
}
void Bot::remove(Task* t) {
    tasks->remove(t);
    if (!t->is_ordered()) base::destroy_object(t);
}
bool Bot::step() {
    if (!tasks) return true;
    Task* next;
    for (Task* t = first_of<Task>(tasks.get()); t; t = next) {
        next = next_of(t);
        if (t->commands || t->start()) t->step();
    }
    return true;
}
KnowledgeMap* Bot::map() const { return mind->map.get(); }
bool Bot::read_tasks(Stream* s) {
    base::destroy_object(tasks.get());
    tasks.value = guest::to_guest(base::load_object(base::kProgram, s, nullptr));
    if (!tasks) return false;
    for (Task* t = first_of<Task>(tasks.get()); t; t = next_of(t)) set(t->bot, this);
    return true;
}
} // namespace hgn::opponents
