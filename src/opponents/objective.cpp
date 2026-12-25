#include "opponents/objective.h"
#include "opponents/master_mind.h"
#include "opponents/propositions.h"
#include <strings.h>

namespace hgn::opponents {
void Objective::construct_as(addr table) {
    base::construct_xiii_node(base::kProgram, this);
    begin(this, table);
    priority = 0;
    assignment = {};
    depends_on = 0;
}
void Objective::Own::list_properties(Objective* o, Texts* names, Texts* values) {
    const auto add = [&](const char* name, const char* value) {
        add_text(names, name);
        add_text(values, value);
    };
    add("ID", std::to_string(o->number()).c_str());
    add("Player", std::to_string(o->player()).c_str());
    add("Priority", !(o->priority >= 0) ? "Off" : std::to_string(int32_t(o->priority * 100.0)).c_str());
    add_text(names, "Assignment");
    if (o->assignment && o->assignment->count) add_numbers(values, o->assignment.get());
    else add_text(values, " ");
}
int32_t Objective::Own::set_property(Objective* o, int32_t place, const char* text) {
    switch (place) {
    case 0: o->set_id(int32_t(uint32_t(std::atoi(text)) << 16) + o->player()); break;
    case 1: o->set_id(std::atoi(text) + int32_t(uint32_t(o->id) & 0xffff0000)); break;
    case 2:
        if (strcasecmp(text, "off") == 0) { o->priority = kOff; break; }
        o->priority = float(std::atoi(text) * double(0.01f));
        if (!(o->priority >= 0)) o->priority = kOff;
        if (o->priority > 1) o->priority = 1;
        break;
    case 3: set_numbers(o->assignment, text); break;
    }
    return 0;
}
void Objective::change_priority(float v) {
    if (priority >= 0 && !(v >= 0)) assign(nullptr);
    set_priority(v);
}
void Objective::assign(const Numbers* units) {
    delete_array(assignment.get());
    assignment = {};
    if (!units) return;
    master_mind()->make_crew(units, this);
    set(assignment, copy_numbers(units));
}
bool Objective::has_unit(int32_t unit) const {
    if (assignment) for (const int32_t n : *assignment) if (n == unit) return true;
    return false;
}
double Objective::effort(const Situation* s) {
    float sum = 0;
    for (int32_t i = 0; const Crew* const c = s->crew(i); ++i) {
        if (c->objective.get() != this || !c->proposition || c->proposition->kind() == TaskKind::Wait) continue;
        sum = float(c->exact_strength() * c->proposition->priority + sum);
        sum = float(master_mind()->nearness(uint32_t(int32_t(c->sector)), uint32_t(int32_t(c->final_destination))) * sum);
    }
    return 0.1f - arc_tangent_times(sum, kOneByPi) * double(-0.2f);
}
void Objective::describe_all(char* text) {
    static constexpr const char* kNames[] = {"Dummy", "Program", "Defend", "Enter", "Destroy", "Control", "Hassle", "Trouble", "Party", "Money", "Contain", "Patrol", "Protect", "Clear", "Backup", "Donut", "Avoid"};
    std::strcpy(text, (kNames[int32_t(kind())] + values_as_text([this](Texts* names, Texts* values) { list_properties(names, values); })).c_str());
}
NodeList* Objective::Own::propose(Objective* o, Situation*) {
    constexpr float kLittle = 0.01f;
    auto* const ideas = base::construct_xiii_list(base::kProgram, allocate<NodeList>());
    if (o->kind() == ObjectiveKind::Dummy) {
        auto* const wait = create<WaitProposition>();
        ideas->append(wait);
        wait->set_priority(kLittle);
    }
    return ideas;
}
} // namespace hgn::opponents
