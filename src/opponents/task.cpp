#include "opponents/task.h"
#include "opponents/master_mind.h"
#include "opponents/cordon.h"
#include <strings.h>

namespace hgn::opponents {
namespace {
constexpr const char* kNames[] = {"Dummy", "Wait", "Move", "Drive", "Attack", "Destroy", "Bomb", "Loot", "Guardborder", "Pushobstacle", "Enter", "Hide", "Chant", "Brick", "Turret", "Beer", "Check",
    "Gas", "Rout", "Guard", "Arrest", "Cordon", "Advance", "Patrol", "Regroup", "SelfDefence", "Program"};
Task* create_task(TaskKind kind) {
    switch (kind) {
    case TaskKind::Dummy: return create<Task>();
    case TaskKind::Wait: return create<WaitTask>();
    case TaskKind::Move: return create<MoveTask>();
    case TaskKind::Drive: return create<DriveTask>();
    case TaskKind::Attack: return create<AttackTask>();
    case TaskKind::Destroy: return create<DestroyTask>();
    case TaskKind::Bomb: return create<BombTask>();
    case TaskKind::Loot: return create<LootTask>();
    case TaskKind::GuardBorder: return create<GuardBorderTask>();
    case TaskKind::PushObstacle: return create<PushObstacleTask>();
    case TaskKind::Enter: return create<EnterTask>();
    case TaskKind::Hide: return create<HideTask>();
    case TaskKind::Chant: return create<ChantTask>();
    case TaskKind::Brick: return create<BrickTask>();
    case TaskKind::Turret: return create<TurretTask>();
    case TaskKind::Beer: return create<BeerTask>();
    case TaskKind::Check: return create<CheckTask>();
    case TaskKind::Gas: return create<GasTask>();
    case TaskKind::Rout: return create<RoutTask>();
    case TaskKind::Guard: return create<GuardTask>();
    case TaskKind::Arrest: return create<ArrestTask>();
    case TaskKind::CordonBorder: return create<CordonBorderTask>();
    case TaskKind::Advance: return create<AdvanceTask>();
    case TaskKind::Patrol: return create<PatrolTask>();
    case TaskKind::SelfDefence: return create<SelfDefenceTask>();
    case TaskKind::Regroup: case TaskKind::Program: return nullptr;
    }
    return nullptr;
}
} // namespace
const char* task_name(TaskKind kind) { return kNames[int32_t(kind)]; }
// A fault of the original: it compares only the beginning with every name and takes the last that fits, so "Guardborder" is "Guard".
Task* task_from_text(const char* text) {
    Task* task = nullptr;
    for (int32_t i = 0; i < int32_t(std::size(kNames)); ++i)
        if (strncasecmp(text, kNames[i], std::strlen(kNames[i])) == 0 && TaskKind(i) != TaskKind::Program) task = create_task(TaskKind(i));
    if (!task) return nullptr;
    const port::Temporary<std::array<char, 272>> word;
    int32_t place = 0;
    for (text = std::strchr(text, ' '); text && std::sscanf(text, "%255s", word->data()) == 1; text = std::strchr(text, ' ')) {
        task->set_property(place++, word->data());
        while (*text == ' ') ++text;
    }
    task->flags |= Task::kOrdered;
    return task;
}
bool is_out_of_fight(const KnownThing* t) { return t->move_number() == move::kGivesUp; }

void Task::construct_as(addr table) {
    base::construct_xiii_node(base::kProgram, this);
    begin(this, table);
    assignment = {};
    bot = {};
    commands = {};
}
KnownUnit* Task::person(int32_t i) const { return master_mind()->unit((*assignment)[i]); }
void Task::assign(CrewAssignment* crew) {
    if (assignment) {
        stop();
        delete_array(assignment.get());
        assignment = {};
    }
    if (!crew) return;
    set(assignment, create_numbers());
    for (int32_t i = 0; i < crew->size(); ++i) {
        const KnownUnit* const u = crew->man(i);
        if (is_fighter(u->kind()) && !u->task()) assignment->append(u->number());
    }
    set(crew->task, this);
}
void Task::dismiss(KnownUnit* u) {
    for (int32_t i = 0; i < assignment->count; ++i) while (i < assignment->count && (*assignment)[i] == u->number()) assignment->erase(i);
    if (Command* const c = u->command.get(); c && c->task.get() == this) {
        c->remove(u);
        u->command = {};
    }
}
bool Task::is_over() { return !assignment || !assignment->count || is_done(); }

bool Task::follow_first_command() {
    if (!Own::step(this)) return false;
    if (!commands->size()) return true;           // the original crashes
    Command* const c = (*commands)[0];
    bool somebody_new = false;
    for (int32_t i = 0; i < people(); ++i) {
        KnownUnit* const u = person(i);
        if (!u || u->command.get() == c) continue;
        c->add(u, false);
        somebody_new = true;
    }
    if (somebody_new) c->issue();
    return true;
}

namespace {
Texts* create_texts() {
    Texts* const t = create_array(original::kCompareTexts);
    t->destroy = base::kProgram.at(0x447eb0);
    t->compare = base::kProgram.at(0x447f10);
    return t;
}
void delete_texts(Texts* t) {
    t->reserve(0, sizeof(base::Text));
    guest::free(guest::to_guest(t));
}
} // namespace
std::string values_as_text(const std::function<void(Texts*, Texts*)>& list) {
    Texts *const names = create_texts(), *const values = create_texts();
    list(names, values);
    std::string text;
    for (int32_t i = 0; i < values->count; ++i) {
        const auto& t = reinterpret_cast<const base::Text*>(values->data.get())[i];
        text += " ";
        if (t.data) text += t.data.get();         // the original crashes at an empty value
    }
    delete_texts(names);
    delete_texts(values);
    return text;
}
void Task::describe(char* text) {
    std::strcpy(text, (task_name(kind()) + values_as_text([this](Texts* names, Texts* values) { list_properties(names, values); })).c_str());
}

void Task::Own::on_free(Task* t) {
    destroy(t->commands);
    delete_array(t->assignment.get());
    t->assignment = {};
}
void Task::Own::name(Task* t, char* text) { std::strcpy(text, task_name(t->kind())); }
void Task::Own::list_properties(Task* t, Texts* names, Texts* values) {
    add_text(names, "Assignment");
    if (t->assignment && t->assignment->count) add_numbers(values, t->assignment.get());
    else add_text(values, "AI");
}
int32_t Task::Own::set_property(Task* t, int32_t place, const char* text) {
    if (place != 0) return 0;
    delete_array(t->assignment.get());
    set(t->assignment, strcasecmp(text, "AI") == 0 ? nullptr : numbers_from_text(text));
    t->stop();
    return -1;
}
bool Task::Own::start(Task* t) {
    t->stop();
    if (!t->assignment || !t->assignment->count) return false;
    set(t->commands, create_objects<Command>(true));
    return true;
}
bool Task::Own::stop(Task* t) {
    destroy(t->commands);
    return true;
}
bool Task::Own::step(Task* t) { return t->commands || t->start(); }
// Somebody has attacked one of the people: they defend themselves against him and all who are with him.
void Task::Own::notice(Task* t, KnownUnit* u, Event e, int32_t who) {
    if (e != Event::Attacked) return;
    const MasterMind* const m = master_mind();
    Numbers* attackers = nullptr;
    if (const KnownUnit* const attacker = m->unit(who)) {
        if (attacker->team() == t->team()) return;
        attackers = create_numbers();
        if (!attacker->crew) attackers->append(who);
        else for (int32_t i = 0; i < attacker->crew->size(); ++i) attackers->append(attacker->crew->man(i)->number());
    } else if (const KnownVehicle* const v = m->vehicle(who)) {
        if (v->team() == t->team()) return;
        attackers = create_numbers();
        for (int32_t i = 0; i < v->people(); ++i) attackers->append(v->person(i));
    }
    if (!attackers) return;
    Task* defence;
    if (t->team() == 3) {
        auto* const d = allocate<SelfDefenceTask>();
        d->construct_against(attackers);
        defence = d;
    } else {
        auto* const a = allocate<AttackTask>();
        a->construct_against(attackers);
        defence = a;
    }
    t->bot->add(defence);
    t->assign(nullptr);
    if (!u || !u->crew) return;             // the original crashes without a unit
    defence->assign(u->crew.get());
    if (!defence->start()) base::destroy_object(defence);
    delete_array(attackers);
    u->crew->task = {};
}
} // namespace hgn::opponents
