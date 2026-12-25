// The mind of the computer's players, its game tree, the players themselves and what they hear.
#include "opponents/bind.h"
#include "opponents/listeners.h"

namespace hgn::opponents {
namespace {
void clear_functions(base::Array* a) { a->destroy = a->compare = a->compare_key = 0; }
void end_array(base::Array* a) { a->reserve(0, 4); }
uint32_t* bits_between(uint32_t* result, int32_t first, int32_t last) {
    *result = 0;
    for (int32_t i = first; i <= last; ++i) *result |= 1u << (i & 31);
    return result;
}
uint32_t* clear_bits(uint32_t* bits, int32_t first, int32_t last) {
    uint32_t mask;
    *bits &= ~*bits_between(&mask, first, last);
    return bits;
}
uint32_t* what_it_depends_on(const Objective* o, uint32_t* result) {
    *result = o->depends_on;
    return result;
}
void thing_created(KnowledgeListener* l, ThingInfo* t, uint32_t) { l->thing_created(t); }
void set_flag_of_criminal(Criminal* c) { c->mark_as_seen(); }

void draw_bot(Bot* b, XIIIGraphicNode* picture, int32_t left, int32_t top, int32_t scale, int32_t) { b->draw(picture, left, top, scale); }

constexpr Binding kBindings[] = {
    // Listeners
    constructor<&TaskListener::construct>(0x478ac0, "TaskListener::TaskListener"),
    method<&TaskListener::noticed>(0x478b30, "TaskListener::noticed"),
    method<&TaskListener::param_changed>(0x478cd0, "TaskListener::param_changed"),
    method<&TaskListener::task_ordered>(0x478d00, "TaskListener::task_ordered"),
    constructor<&KnowledgeListener::construct>(0x478e00, "KnowledgeListener::KnowledgeListener"),
    method<&KnowledgeListener::map_changed>(0x478e70, "KnowledgeListener::map_changed"),
    function<&thing_created>(0x478ea0, "KnowledgeListener::thing_created"),
    method<&KnowledgeListener::unit_moved>(0x478eb0, "KnowledgeListener::unit_moved"),
    method<&KnowledgeListener::param_changed>(0x478ed0, "KnowledgeListener::param_changed"),
    method<&KnowledgeListener::objective_ordered>(0x478f20, "KnowledgeListener::objective_ordered"),
    // MasterMind
    factory<MasterMind>(0x479200, "new MasterMind"),
    method<&MasterMind::read_objectives>(0x479320, "MasterMind::read_objectives"),
    method<&MasterMind::write_objectives>(0x479350, "MasterMind::write_objectives"),
    method<&MasterMind::read_criminals>(0x4793f0, "MasterMind::read_criminals"),
    method<&MasterMind::write_criminals>(0x479420, "MasterMind::write_criminals"),
    constant<int32_t(1)>(0x479440, "always_after"),
    function<&collect_children>(0x479450, "collect_children"),
    constructor<&MasterMind::construct>(0x4794b0, "MasterMind::MasterMind"),
    method<&MasterMind::on_free>(0x4795e0, "MasterMind::on_free"),
    function<&end_array>(0x4796d0, "OpenSituations::~OpenSituations"),
    method<&MasterMind::watch>(0x479720, "MasterMind::watch"),
    method<&MasterMind::add_thing>(0x479af0, "MasterMind::add_thing"),
    method<&MasterMind::put_thing>(0x479e70, "MasterMind::put_thing"),
    method<&MasterMind::unit>(0x479ef0, "MasterMind::unit"),
    method<&MasterMind::building>(0x479f20, "MasterMind::building"),
    method<&MasterMind::vehicle>(0x479f50, "MasterMind::vehicle"),
    method<&MasterMind::thing>(0x479f80, "MasterMind::thing"),
    method<&MasterMind::container_of>(0x479fa0, "MasterMind::container_of"),
    method<&MasterMind::thing_on>(0x47a010, "MasterMind::thing_on"),
    method<&MasterMind::sector>(0x47a050, "MasterMind::sector"),
    method<&MasterMind::sector_at>(0x47a070, "MasterMind::sector_at"),
    method<&MasterMind::nearest_sector>(0x47a0b0, "MasterMind::nearest_sector"),
    method<&MasterMind::path>(0x47a120, "MasterMind::path"),
    method<&MasterMind::unit_moved>(0x47a340, "MasterMind::unit_moved"),
    function<&clear_functions>(0x47a6d0, "clear_functions"),
    method<&MasterMind::make_crew>(0x47a6e0, "MasterMind::make_crew"),
    method<&MasterMind::add_to_crew>(0x47a8b0, "MasterMind::add_to_crew"),
    method<&MasterMind::first_round>(0x47ac00, "MasterMind::first_round"),
    method<&MasterMind::update_crews>(0x47ad10, "MasterMind::update_crews"),
    method<&MasterMind::begin_task>(0x47af10, "MasterMind::begin_task"),
    method<&MasterMind::choose_line>(0x47b060, "MasterMind::choose_line"),
    method<&MasterMind::next_round>(0x47b190, "MasterMind::next_round"),
    method<&MasterMind::remove_idle_tasks>(0x47b8e0, "MasterMind::remove_idle_tasks"),
    method<&MasterMind::step>(0x47b9e0, "MasterMind::step"),
    method<&MasterMind::likelihood>(0x47bc60, "MasterMind::likelihood"),
    method<&MasterMind::bot>(0x47bd20, "MasterMind::bot"),
    method<&MasterMind::crew_with_estimate>(0x47bd40, "MasterMind::crew_with_estimate"),
    method<&MasterMind::crew>(0x47bd80, "MasterMind::crew"),
    method<&MasterMind::add_crime>(0x47bdb0, "MasterMind::add_crime"),
    tool<&add_trouble>(0x47bef0, "add_trouble"),
    tool<&set_flag_of_criminal>(0x47bf10, "Criminal::mark_as_seen"),
    method<&MasterMind::command_objective>(0x47bf20, "MasterMind::command_objective"),
    method<&MasterMind::command_police>(0x47c030, "MasterMind::command_police"),
    method<&MasterMind::distance>(0x47c270, "MasterMind::distance"),
    method<&MasterMind::nearness>(0x47c310, "MasterMind::nearness"),
    // Players
    factory<Bot>(0x47c6c0, "new Bot"),
    method<&Bot::order>(0x47c890, "Bot::order"),
    method<&Bot::read_tasks>(0x47c8d0, "Bot::read_tasks"),
    method<&Bot::write_tasks>(0x47c920, "Bot::write_tasks"),
    method<&Bot::on_free>(0x47c940, "Bot::on_free"),
    method<&Bot::step>(0x47c950, "Bot::step"),
    method<&Bot::add>(0x47ca50, "Bot::add"),
    method<&Bot::remove>(0x47ca70, "Bot::remove"),
    method<&Bot::map>(0x47cb00, "Bot::map"),
    // Situations
    factory<Situation>(0x488630, "new Situation"),
    constructor<&Situation::construct>(0x4887d0, "Situation::Situation"),
    constructor<&Situation::construct_child>(0x488860, "Situation::Situation(parent)"),
    method<&Situation::on_delete>(0x488920, "Situation::~Situation"),
    method<&Situation::on_free>(0x488940, "Situation::on_free"),
    method<&Situation::strength_of>(0x488a70, "Situation::strength_of"),
    method<&Situation::strength_of_others>(0x488a90, "Situation::strength_of_others"),
    method<&Situation::trouble_in>(0x488ad0, "Situation::trouble_in"),
    method<&Situation::next_ply>(0x488ae0, "Situation::next_ply"),
    method<&Situation::expand>(0x488c50, "Situation::expand"),
    method<&Situation::first_of_player>(0x489050, "Situation::first_of_player"),
    method<&Situation::likeliest>(0x489090, "Situation::likeliest"),
    method<&Situation::set_money>(0x489140, "Situation::set_money"),
    method<&Situation::compute_strength>(0x489190, "Situation::compute_strength"),
    method<&Situation::compute_vehicles>(0x489340, "Situation::compute_vehicles"),
    method<&Situation::compute_trouble>(0x489400, "Situation::compute_trouble"),
    method<&Situation::compute_scores>(0x489480, "Situation::compute_scores"),
    method<&Situation::pass_up>(0x489620, "Situation::pass_up"),
    method<&Situation::replace_moved_crew>(0x4896e0, "Situation::replace_moved_crew"),
    method<&Situation::replace_crew>(0x489790, "Situation::replace_crew"),
    method<&Situation::add_crew>(0x489950, "Situation::add_crew"),
    method<&Situation::remove_crew>(0x489af0, "Situation::remove_crew"),
    method<&Situation::crew_with_id>(0x489cd0, "Situation::crew_with_id"),
    tool<&bits_between>(0x48a1d0, "bits_between"),
    function<&clear_bits>(0x48a200, "clear_bits"),
    function<&what_it_depends_on>(0x48a230, "Objective::get_depends_on"),
    // The debug mode
    method<&MasterMind::draw>(0x47a3c0, "MasterMind::draw"),
    method<&MasterMind::on_key>(0x47a480, "MasterMind::on_key"),
    plain<&set_player_colors>(0x47c800, "set_player_colors"),
    function<&draw_bot>(0x47caa0, "Bot::draw"),
    plain<&draw_text>(0x47cf60, "draw_text"),
    method<&Crew::draw>(0x480c90, "Crew::draw"),
    method<&Situation::draw>(0x489d10, "Situation::draw"),
};
} // namespace
std::span<const Binding> mind_bindings() { return kBindings; }
} // namespace hgn::opponents
