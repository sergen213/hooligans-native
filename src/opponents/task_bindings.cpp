// Tasks and commands.
#include "opponents/bind.h"
#include "opponents/tasks.h"

namespace hgn::opponents {
namespace {
constexpr int32_t kTextBytes = sizeof(base::Text);
bool write_assignment(const Task* t, Stream* s) { return write_numbers(t->assignment.get(), s); }
bool read_assignment(Task* t, Stream* s) {
    set(t->assignment, read_numbers(s));
    return true;
}
int32_t compare_texts(const addr* a, const addr* b) { return base::compare_text_elements(a, b); }
void set_count_of_texts(Texts* t, int32_t n) { t->reserve(n, kTextBytes); }
Command* construct_command(Command* c, Bot* b, Task* t) {
    c->construct(Command::kTable, b, t);
    return c;
}
void remove_from_command(Command* c, KnownUnit* u, bool) { c->remove(u); }
void light_red(const Task*, sRGB* c) { *c = {0x20, 0x20, 0xb0}; }

constexpr Binding kBindings[] = {
    // Lists as text and in files
    plain<&read_numbers>(0x47cb10, "Numbers::read"),
    plain<&write_numbers>(0x47cc00, "Numbers::write"),
    plain<&text_from_numbers>(0x47cc50, "text_from_numbers"),
    plain<&numbers_from_text>(0x47cd40, "numbers_from_text"),
    plain<&compare_texts>(0x47e750, "compare_texts"),
    function<&set_count_of_texts>(0x47e760, "Texts::set_count"),
    // Task
    factory<Task>(0x47d000, "new Task"),
    function<&read_assignment>(0x47d0f0, "Task::read_assignment"),
    function<&write_assignment>(0x47d110, "Task::write_assignment"),
    method<&Task::describe>(0x47d780, "Task::describe"),
    constructor<&Task::construct>(0x47d9b0, "Task::Task"),
    function<&Task::Own::on_free>(0x47d9d0, "Task::on_free"),
    function<&Task::Own::name>(0x47da10, "Task::name"),
    function<&Task::Own::list_properties>(0x47da50, "Task::list_properties"),
    method<&Task::assign>(0x47dbc0, "Task::assign"),
    method<&Task::dismiss>(0x47dd50, "Task::dismiss"),
    function<&Task::Own::start>(0x47ddd0, "Task::start"),
    function<&Task::Own::stop>(0x47de60, "Task::stop"),
    function<&Task::Own::set_property>(0x47de80, "Task::set_property"),
    function<&Task::Own::step>(0x47df00, "Task::step"),
    function<&Task::Own::notice>(0x47df20, "Task::notice"),
    method<&Task::is_over>(0x47e2b0, "Task::is_over"),
    method<&Task::add>(0x47e2d0, "Task::add"),
    method<&Task::remove>(0x47e310, "Task::remove"),
    function<&Task::Own::color>(0x47e780, "Task::color"),
    // Self-defence
    factory<SelfDefenceTask>(0x47e870, "new SelfDefenceTask"),
    constructor<&SelfDefenceTask::construct>(0x47e970, "SelfDefenceTask::SelfDefenceTask"),
    constructor<&SelfDefenceTask::construct_against>(0x47e990, "SelfDefenceTask::SelfDefenceTask(attackers)"),
    method<&SelfDefenceTask::on_free>(0x47eaa0, "SelfDefenceTask::on_free"),
    method<&SelfDefenceTask::list_properties>(0x47eab0, "SelfDefenceTask::list_properties"),
    method<&SelfDefenceTask::start>(0x47ec40, "SelfDefenceTask::start"),
    method<&SelfDefenceTask::step>(0x47ee20, "SelfDefenceTask::step"),
    method<&SelfDefenceTask::notice>(0x47f5e0, "SelfDefenceTask::notice"),
    method<&SelfDefenceTask::is_done>(0x47f700, "SelfDefenceTask::is_done"),
    constant<TaskKind::SelfDefence>(0x47f720, "SelfDefenceTask::kind"),
    function<&light_red>(0x47f730, "SelfDefenceTask::color"),
    // Other tasks
    factory<PoliceTask>(0x49c0a0, "new PoliceTask"),
    method<&PoliceTask::notice>(0x49c130, "PoliceTask::notice"),
    factory<WaitTask>(0x49a130, "new WaitTask"),
    constructor<&WaitTask::construct>(0x49a1c0, "WaitTask::WaitTask"),
    method<&WaitTask::start>(0x49a200, "WaitTask::start"),
    method<&WaitTask::step>(0x49a2b0, "WaitTask::step"),
    // Commands
    method<&Command::on_free>(0x49a4a0, "Command::on_free"),
    method<&Command::issue>(0x49a560, "Command::issue"),
    method<&Command::release_all>(0x49a800, "Command::release_all"),
    method<&Command::add>(0x49a850, "Command::add"),
    function<&remove_from_command>(0x49a9f0, "Command::remove"),
    method<&Command::unit>(0x49aa50, "Command::unit"),
    function<&construct_go_to_sector>(0x49aa60, "Command::go_to_sector"),
    function<&construct_drive_to_sector>(0x49ab50, "Command::drive_to_sector"),
    function<&construct_go_to>(0x49ac40, "Command::go_to"),
    function<&construct_stop>(0x49ad20, "Command::stop"),
    function<&construct_run>(0x49adb0, "Command::run"),
    function<&construct_patrol>(0x49ae70, "Command::patrol"),
    function<&construct_go_to_border>(0x49af30, "Command::go_to_border"),
    function<&construct_approach>(0x49b010, "Command::approach"),
    function<&construct_cordon>(0x49b0d0, "Command::cordon"),
    function<&construct_flee>(0x49b190, "Command::flee"),
    function<&construct_attack>(0x49b250, "Command::attack"),
    function<&construct_throw_brick>(0x49b2f0, "Command::throw_brick"),
    function<&construct_shoot>(0x49b3b0, "Command::shoot"),
    function<&construct_arrest>(0x49b470, "Command::arrest"),
    function<&construct_destroy>(0x49b530, "Command::destroy"),
    function<&construct_bomb>(0x49b5f0, "Command::bomb"),
    function<&construct_throw_molotov>(0x49b6c0, "Command::throw_molotov"),
    function<&construct_loot>(0x49b780, "Command::loot"),
    function<&construct_enter>(0x49b840, "Command::enter"),
    function<&construct_leave>(0x49b900, "Command::leave"),
    function<&construct_burgle>(0x49b9e0, "Command::burgle"),
    function<&construct_enter_vehicle>(0x49baa0, "Command::enter_vehicle"),
    function<&construct_leave_vehicle>(0x49bb60, "Command::leave_vehicle"),
    function<&construct_attack_vehicle>(0x49bc20, "Command::attack_vehicle"),
    function<&construct_push>(0x49bcc0, "Command::push"),
    function<&construct_throw_from_pile>(0x49bd90, "Command::throw_from_pile"),
    function<&construct_chant>(0x49be70, "Command::chant"),
    function<&construct_gas>(0x49bf20, "Command::gas"),
    function<&construct_command>(0x49bfe0, "Command::Command"),
    method<&ThingCommand::own_x>(0x49be50, "ThingCommand::x"),
    method<&ThingCommand::own_y>(0x49be60, "ThingCommand::y"),
    method<&PlaceCommand::own_x>(0x49c080, "PlaceCommand::x"),
    method<&PlaceCommand::own_y>(0x49c090, "PlaceCommand::y"),
};
} // namespace
std::span<const Binding> task_bindings() { return kBindings; }
} // namespace hgn::opponents
