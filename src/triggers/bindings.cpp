// Events and goals of the missions (Logix.dll). Where the rewritten functions sit in the original files.
#include "image/image.h"
#include "triggers/bindings.h"
#include "triggers/actions.h"
#include "triggers/arrivals.h"
#include "triggers/conditions.h"
#include "triggers/score.h"
#include "triggers/spawn_actions.h"
#include "triggers/town.h"
#include "triggers/victory.h"
#include <cstdio>

namespace hgn::triggers {
namespace {
using port::Binding;
using port::Convention;

// ---- C++ functions as the original's callers know them --------------------------------------------------
template <auto Member> struct Method;
template <class T, class R, class... A, R (T::*Member)(A...)> struct Method<Member> {
    static R call(T* self, A... a) { return (self->*Member)(a...); }
    static T* construct(T* self, A... a) { (self->*Member)(a...); return self; }
    static T* create_empty() { return create<T>(A{}...); }
};
template <class T, class R, class... A, R (T::*Member)(A...) const> struct Method<Member> {
    static R call(const T* self, A... a) { return (self->*Member)(a...); }
};
// The classes of the original: objects whose values a stream sets.
template <class T> T* create_of_class(const void*) {
    if constexpr (requires(T t) { t.construct(); }) return create<T>();
    else return Method<&T::construct>::create_empty();
}

constexpr const char* kLogix = "logix";
template <auto Member> constexpr Binding method(port::addr at, const char* name) { return port::bind<&Method<Member>::call>(kLogix, at, name); }
template <auto Member> constexpr Binding constructor(port::addr at, const char* name) { return port::bind<&Method<Member>::construct>(kLogix, at, name); }
template <class T> constexpr Binding factory(port::addr at, const char* name) { return port::bind<&create_of_class<T>>(kLogix, at, name); }
template <auto Fn> constexpr Binding function(port::addr at, const char* name) { return port::bind<Fn>(kLogix, at, name); }
template <auto Fn> constexpr Binding tool(port::addr at, const char* name) { return port::bind<Fn, Convention::Stdcall>(kLogix, at, name); } // a method that does not need its object
template <auto Fn> constexpr Binding plain(port::addr at, const char* name) { return port::bind<Fn, Convention::Cdecl>(kLogix, at, name); }

bool does_not_count_down(const Event*) { return false; }
bool always(const Object*, const void*) { return true; }
void no_properties(const Editable*, base::Array*, base::Array*) {}
int32_t keep_place(const Editable*, int32_t place, const char*) { return place; }

char* show_bool(bool v, char* text) { return std::strcpy(text, v ? "1: true" : "0: false"); }
char* show_number(int32_t v, char* text) { return std::sprintf(text, "%d", v), text; }
char* show_unsigned(uint32_t v, char* text) { return std::sprintf(text, "%u", v), text; }
char* show_float(float v, char* text) { return std::sprintf(text, "%.3f", double(v)), text; }
char* show_comparison(Comparison c, char* text) { return std::strcpy(text, sign_of(c)); }
bool compare_number(int32_t v, Comparison c, float limit) { return holds(v, c, int32_t(int64_t(limit))); }
bool read_numbers(Stream* s, Numbers* numbers) { return read(s, *numbers); }
bool write_numbers(Stream* s, const Numbers* numbers) { return write(s, *numbers); }

// ---- the two lists of the editor ------------------------------------------------------------------------
constexpr int32_t kTextBytes = sizeof(base::Text);
base::Array* append_text(base::Array* list, const base::Text* text) {
    if (list->resize(list->count + 1, kTextBytes)) reinterpret_cast<base::Text*>(list->data.get())[list->count - 1].assign(*text);
    return list;
}
bool grow_texts(base::Array* list, int32_t by) { return list->resize(list->count + by, kTextBytes); }
int32_t compare_texts(const addr* a, const addr* b) { return base::compare_text_elements(a, b); }
base::Array* construct_texts(base::Array* list) {
    list->compare_key = {};
    list->data = {};
    list->capacity = list->count = 0;
    list->step = 16;
    list->destroy = original::at(original::kClearText);
    list->compare = original::at(original::kCompareTexts);
    return list;
}
void end_texts(base::Array* list) { list->reserve(0, kTextBytes); }
void get_properties(Event* e, addr* names, addr* values) {
    const PropertyList list = PropertyList::of_editor();
    list.names()->reserve(0, kTextBytes);
    list.values()->reserve(0, kTextBytes);
    *names = guest::to_guest(list.names());
    *values = guest::to_guest(list.values());
    port::virtual_call<void>(e, 37);
}
// Both lists are global objects of the original.
template <addr List, addr Close> void open_editor_list() {
    construct_texts(guest::ptr<base::Array>(original::at(List)));
    if (!image::is_built(original::kModule)) original::call_c<int32_t(addr)>(original::kAtExit, original::at(Close)); // nobody needs it at the end of the program
}
template <addr List, uint8_t Closed> void close_editor_list() {
    uint8_t& closed = guest::ref<uint8_t>(original::at(original::kEditorListsClosed));
    if (closed & Closed) return;
    closed |= Closed;
    end_texts(guest::ptr<base::Array>(original::at(List)));
}

constexpr Binding kBindings[] = {
    // CustomTrigger
    factory<CustomTrigger>(0x1002dcd0, "new CustomTrigger"),
    constructor<&CustomTrigger::construct>(0x1002e140, "CustomTrigger::CustomTrigger"),
    method<&CustomTrigger::on_free>(0x1002e1f0, "CustomTrigger::on_free"),
    method<&CustomTrigger::execute>(0x1002e210, "CustomTrigger::execute"),
    method<&CustomTrigger::title>(0x1002e2b0, "CustomTrigger::title"),
    method<&CustomTrigger::describe>(0x1002e2f0, "CustomTrigger::describe"),
    method<&CustomTrigger::list_properties>(0x1002e330, "CustomTrigger::list_properties"),
    method<&CustomTrigger::set_property>(0x1002eba0, "CustomTrigger::set_property"),
    // Tools of the classes
    function<&does_not_count_down>(0x1002e2a0, "Event::counts_down"),
    tool<&make_condition>(0x1002ed20, "make_condition"),
    tool<&make_action>(0x1002f0e0, "make_action"),
    method<&CustomTrigger::enable>(0x1002f790, "CustomTrigger::enable"),
    function<&grow_texts>(0x100331e0, "PropertyList::grow"),
    tool<&plan_from_text>(0x10033480, "plan_from_text"),
    tool<&event_from_text>(0x10035990, "event_from_text"),
    tool<&plan_from_text>(0x10037680, "plan_from_text"),
    function<&no_properties>(0x1003d020, "Editable::list_properties"),
    function<&keep_place>(0x1003d030, "Editable::set_property"),
    tool<&compare_number>(0x10041e70, "ThingCondition::compare"),
    tool<&show_bool>(0x10043490, "show_bool"),
    tool<&show_number>(0x100434d0, "show_number"),
    tool<&show_unsigned>(0x100434f0, "show_unsigned"),
    tool<&show_float>(0x10043510, "show_float"),
    tool<&to_bool>(0x10043540, "to_bool"),
    tool<&to_number>(0x10043580, "to_number"),
    tool<&to_float>(0x100435b0, "to_float"),
    tool<&to_comparison>(0x100435f0, "to_comparison"),
    tool<&show_comparison>(0x10043630, "sign_of"),
    tool<&write_numbers>(0x100436a0, "write_numbers"),
    tool<&read_numbers>(0x10043700, "read_numbers"),
    function<&append_text>(0x10048be0, "PropertyList::append"),
    method<&TramTrigger::is_announced>(0x100497e0, "TramTrigger::is_announced"),
    plain<&open_editor_list<original::kEditorValues, 0x1004b870>>(0x1004b7b0, "open_editor_values"),
    function<&construct_texts>(0x1004b7d0, "PropertyList::construct_texts"),
    plain<&compare_texts>(0x1004b860, "PropertyList::compare_texts"),
    plain<&close_editor_list<original::kEditorValues, 1>>(0x1004b870, "close_editor_values"),
    function<&end_texts>(0x1004b890, "PropertyList::end_texts"),
    plain<&open_editor_list<original::kEditorNames, 0x1004b900>>(0x1004b8e0, "open_editor_names"),
    plain<&close_editor_list<original::kEditorNames, 2>>(0x1004b900, "close_editor_names"),
    method<&Event::planned_time>(0x1004b940, "Event::planned_time"),
    method<&Event::is_due>(0x1004b960, "Event::is_due"),
    function<&always>(0x1004b980, "Event::accept"),
    function<&get_properties>(0x1004b9b0, "Event::get_properties"),
    // Action
    factory<Action>(0x1002f7d0, "new Action"),
    method<&Action::describe>(0x1002f860, "Action::describe"),
    // BotObjectiveAction
    factory<BotObjectiveAction>(0x1002f880, "new BotObjectiveAction"),
    constructor<&BotObjectiveAction::construct>(0x1002fab0, "BotObjectiveAction::BotObjectiveAction"),
    method<&BotObjectiveAction::execute>(0x1002fad0, "BotObjectiveAction::execute"),
    method<&BotObjectiveAction::list_properties>(0x1002faf0, "BotObjectiveAction::list_properties"),
    method<&BotObjectiveAction::describe>(0x1002fe10, "BotObjectiveAction::describe"),
    method<&BotObjectiveAction::set_property>(0x1003c030, "BotObjectiveAction::set_property"),
    // BotTaskAction
    factory<BotTaskAction>(0x1002fe30, "new BotTaskAction"),
    constructor<&BotTaskAction::construct>(0x1002fff0, "BotTaskAction::BotTaskAction"),
    method<&BotTaskAction::execute>(0x10030010, "BotTaskAction::execute"),
    method<&BotTaskAction::list_properties>(0x10030030, "BotTaskAction::list_properties"),
    method<&BotTaskAction::set_property>(0x10030280, "BotTaskAction::set_property"),
    method<&BotTaskAction::describe>(0x10030310, "BotTaskAction::describe"),
    // DisableAction
    factory<DisableAction>(0x10030330, "new DisableAction"),
    constructor<&DisableAction::construct>(0x10030460, "DisableAction::DisableAction"),
    method<&DisableAction::execute>(0x10030480, "DisableAction::execute"),
    method<&DisableAction::list_properties>(0x100304b0, "DisableAction::list_properties"),
    method<&DisableAction::describe>(0x100305d0, "DisableAction::describe"),
    method<&DisableAction::set_property>(0x1003cad0, "DisableAction::set_property"),
    // EnableAction
    factory<EnableAction>(0x100305f0, "new EnableAction"),
    constructor<&EnableAction::construct>(0x100306a0, "EnableAction::EnableAction"),
    method<&EnableAction::execute>(0x100306c0, "EnableAction::execute"),
    method<&EnableAction::list_properties>(0x100306f0, "EnableAction::list_properties"),
    method<&EnableAction::describe>(0x10030710, "EnableAction::describe"),
    // SpawnAction
    factory<SpawnAction>(0x10030730, "new SpawnAction"),
    method<&SpawnAction::read_buildings>(0x100309b0, "SpawnAction::read_buildings"),
    method<&SpawnAction::write_buildings>(0x10030a50, "SpawnAction::write_buildings"),
    method<&SpawnAction::read_units>(0x10030ad0, "SpawnAction::read_units"),
    method<&SpawnAction::write_units>(0x10030af0, "SpawnAction::write_units"),
    constructor<&SpawnAction::construct>(0x10030b10, "SpawnAction::SpawnAction"),
    method<&SpawnAction::on_delete>(0x10030c40, "SpawnAction::on_delete"),
    method<&SpawnAction::execute>(0x10030ce0, "SpawnAction::execute"),
    method<&SpawnAction::list_properties>(0x10030f00, "SpawnAction::list_properties"),
    method<&SpawnAction::set_property>(0x10031420, "SpawnAction::set_property"),
    method<&SpawnAction::describe>(0x100314e0, "SpawnAction::describe"),
    // SpawnWithOrdersAction
    factory<SpawnWithOrdersAction>(0x10031500, "new SpawnWithOrdersAction"),
    method<&SpawnWithOrdersAction::read_places>(0x10031970, "SpawnWithOrdersAction::read_places"),
    method<&SpawnWithOrdersAction::write_places>(0x10031990, "SpawnWithOrdersAction::write_places"),
    method<&SpawnWithOrdersAction::read_units>(0x100319b0, "SpawnWithOrdersAction::read_units"),
    method<&SpawnWithOrdersAction::write_units>(0x100319d0, "SpawnWithOrdersAction::write_units"),
    method<&SpawnWithOrdersAction::read_orders>(0x100319f0, "SpawnWithOrdersAction::read_orders"),
    method<&SpawnWithOrdersAction::write_orders>(0x10031aa0, "SpawnWithOrdersAction::write_orders"),
    method<&SpawnWithOrdersAction::read_weapon>(0x10031b30, "SpawnWithOrdersAction::read_weapon"),
    method<&SpawnWithOrdersAction::write_weapon>(0x10031bb0, "SpawnWithOrdersAction::write_weapon"),
    constructor<&SpawnWithOrdersAction::construct>(0x10031c30, "SpawnWithOrdersAction::SpawnWithOrdersAction"),
    method<&SpawnWithOrdersAction::on_delete>(0x10031df0, "SpawnWithOrdersAction::on_delete"),
    method<&SpawnWithOrdersAction::execute>(0x10031e90, "SpawnWithOrdersAction::execute"),
    method<&SpawnWithOrdersAction::list_properties>(0x10032360, "SpawnWithOrdersAction::list_properties"),
    method<&SpawnWithOrdersAction::set_property>(0x10033210, "SpawnWithOrdersAction::set_property"),
    method<&SpawnWithOrdersAction::describe>(0x100336b0, "SpawnWithOrdersAction::describe"),
    // TrainAction
    factory<TrainAction>(0x100336d0, "new TrainAction"),
    constructor<&TrainAction::construct>(0x10033af0, "TrainAction::TrainAction"),
    method<&TrainAction::on_delete>(0x10033bd0, "TrainAction::on_delete"),
    method<&TrainAction::execute>(0x10033c30, "TrainAction::execute"),
    method<&TrainAction::list_properties>(0x10033cf0, "TrainAction::list_properties"),
    method<&TrainAction::set_property>(0x10034260, "TrainAction::set_property"),
    method<&TrainAction::describe>(0x10034310, "TrainAction::describe"),
    method<&TrainAction::read_passengers>(0x10045770, "TrainAction::read_passengers"),
    method<&TrainAction::write_passengers>(0x10045790, "TrainAction::write_passengers"),
    // TramAction
    factory<TramAction>(0x10034330, "new TramAction"),
    constructor<&TramAction::construct>(0x10034690, "TramAction::TramAction"),
    method<&TramAction::on_delete>(0x10034780, "TramAction::on_delete"),
    method<&TramAction::execute>(0x100347e0, "TramAction::execute"),
    method<&TramAction::list_properties>(0x100348b0, "TramAction::list_properties"),
    method<&TramAction::set_property>(0x10034c60, "TramAction::set_property"),
    method<&TramAction::describe>(0x10034cf0, "TramAction::describe"),
    // OfferUnitsAction
    factory<OfferUnitsAction>(0x10034d10, "new OfferUnitsAction"),
    method<&OfferUnitsAction::write_units>(0x10034f60, "OfferUnitsAction::write_units"),
    constructor<&OfferUnitsAction::construct>(0x10034f80, "OfferUnitsAction::OfferUnitsAction"),
    method<&OfferUnitsAction::on_delete>(0x10035070, "OfferUnitsAction::on_delete"),
    method<&OfferUnitsAction::execute>(0x100350d0, "OfferUnitsAction::execute"),
    method<&OfferUnitsAction::list_properties>(0x10035140, "OfferUnitsAction::list_properties"),
    method<&OfferUnitsAction::describe>(0x10035460, "OfferUnitsAction::describe"),
    method<&OfferUnitsAction::read_units>(0x1003d9a0, "OfferUnitsAction::read_units"),
    method<&OfferUnitsAction::set_property>(0x1003dee0, "OfferUnitsAction::set_property"),
    // InsertEventAction
    factory<InsertEventAction>(0x10035480, "new InsertEventAction"),
    constructor<&InsertEventAction::construct>(0x10035640, "InsertEventAction::InsertEventAction"),
    method<&InsertEventAction::execute>(0x10035660, "InsertEventAction::execute"),
    method<&InsertEventAction::list_properties>(0x10035680, "InsertEventAction::list_properties"),
    method<&InsertEventAction::set_property>(0x10035900, "InsertEventAction::set_property"),
    method<&InsertEventAction::describe>(0x10035970, "InsertEventAction::describe"),
    // CommandAction
    factory<CommandAction>(0x10035a40, "new CommandAction"),
    method<&CommandAction::read_units>(0x10035ee0, "CommandAction::read_units"),
    method<&CommandAction::write_units>(0x10035f70, "CommandAction::write_units"),
    constructor<&CommandAction::construct>(0x10035ff0, "CommandAction::CommandAction"),
    method<&CommandAction::on_delete>(0x100360d0, "CommandAction::on_delete"),
    method<&CommandAction::on_free>(0x10036130, "CommandAction::on_free"),
    method<&CommandAction::execute>(0x10036150, "CommandAction::execute"),
    method<&CommandAction::list_properties>(0x10036500, "CommandAction::list_properties"),
    method<&CommandAction::set_property>(0x10037400, "CommandAction::set_property"),
    method<&CommandAction::describe>(0x10037660, "CommandAction::describe"),
    // MakeThingAction
    factory<MakeThingAction>(0x100378b0, "new MakeThingAction"),
    constructor<&MakeThingAction::construct>(0x10037bf0, "MakeThingAction::MakeThingAction"),
    method<&MakeThingAction::execute>(0x10037c20, "MakeThingAction::execute"),
    method<&MakeThingAction::list_properties>(0x10037c50, "MakeThingAction::list_properties"),
    method<&MakeThingAction::set_property>(0x100380f0, "MakeThingAction::set_property"),
    method<&MakeThingAction::describe>(0x100381e0, "MakeThingAction::describe"),
    // VictoryAction
    factory<VictoryAction>(0x10038220, "new VictoryAction"),
    constructor<&VictoryAction::construct>(0x100383d0, "VictoryAction::VictoryAction"),
    method<&VictoryAction::execute>(0x100383f0, "VictoryAction::execute"),
    method<&VictoryAction::list_properties>(0x10038420, "VictoryAction::list_properties"),
    method<&VictoryAction::describe>(0x10038620, "VictoryAction::describe"),
    // BorderAction
    factory<BorderAction>(0x10038650, "new BorderAction"),
    constructor<&BorderAction::construct>(0x10038800, "BorderAction::BorderAction"),
    method<&BorderAction::execute>(0x10038820, "BorderAction::execute"),
    method<&BorderAction::list_properties>(0x10038860, "BorderAction::list_properties"),
    method<&BorderAction::describe>(0x10038a60, "BorderAction::describe"),
    method<&BorderAction::set_property>(0x1003cf10, "BorderAction::set_property"),
    // VehicleAction
    factory<VehicleAction>(0x10038a80, "new VehicleAction"),
    method<&VehicleAction::read_passengers>(0x10039020, "VehicleAction::read_passengers"),
    method<&VehicleAction::write_passengers>(0x100390b0, "VehicleAction::write_passengers"),
    method<&VehicleAction::read_weapon>(0x10039130, "VehicleAction::read_weapon"),
    method<&VehicleAction::write_weapon>(0x100391b0, "VehicleAction::write_weapon"),
    constructor<&VehicleAction::construct>(0x10039230, "VehicleAction::VehicleAction"),
    method<&VehicleAction::on_delete>(0x10039360, "VehicleAction::on_delete"),
    method<&VehicleAction::execute>(0x100393c0, "VehicleAction::execute"),
    method<&VehicleAction::list_properties>(0x10039770, "VehicleAction::list_properties"),
    method<&VehicleAction::set_property>(0x1003a2c0, "VehicleAction::set_property"),
    method<&VehicleAction::describe>(0x1003a440, "VehicleAction::describe"),
    // PlayerBusAction
    factory<PlayerBusAction>(0x1003a460, "new PlayerBusAction"),
    method<&PlayerBusAction::read_leaders>(0x1003a620, "PlayerBusAction::read_leaders"),
    method<&PlayerBusAction::write_leaders>(0x1003a640, "PlayerBusAction::write_leaders"),
    constructor<&PlayerBusAction::construct>(0x1003a660, "PlayerBusAction::PlayerBusAction"),
    method<&PlayerBusAction::on_delete>(0x1003a740, "PlayerBusAction::on_delete"),
    method<&PlayerBusAction::execute>(0x1003a7d0, "PlayerBusAction::execute"),
    method<&PlayerBusAction::list_properties>(0x1003ade0, "PlayerBusAction::list_properties"),
    method<&PlayerBusAction::set_property>(0x1003aff0, "PlayerBusAction::set_property"),
    method<&PlayerBusAction::describe>(0x1003b040, "PlayerBusAction::describe"),
    // StopTrafficAction
    factory<StopTrafficAction>(0x1003b060, "new StopTrafficAction"),
    constructor<&StopTrafficAction::construct>(0x1003b180, "StopTrafficAction::StopTrafficAction"),
    method<&StopTrafficAction::execute>(0x1003b1a0, "StopTrafficAction::execute"),
    method<&StopTrafficAction::list_properties>(0x1003b1b0, "StopTrafficAction::list_properties"),
    method<&StopTrafficAction::describe>(0x1003b2d0, "StopTrafficAction::describe"),
    // PlayerParamAction
    factory<PlayerParamAction>(0x1003b2f0, "new PlayerParamAction"),
    constructor<&PlayerParamAction::construct>(0x1003b5b0, "PlayerParamAction::PlayerParamAction"),
    method<&PlayerParamAction::execute>(0x1003b5e0, "PlayerParamAction::execute"),
    method<&PlayerParamAction::list_properties>(0x1003b620, "PlayerParamAction::list_properties"),
    method<&PlayerParamAction::set_property>(0x1003b9e0, "PlayerParamAction::set_property"),
    method<&PlayerParamAction::describe>(0x1003ba70, "PlayerParamAction::describe"),
    // TriggerPropertyAction
    factory<TriggerPropertyAction>(0x1003ba90, "new TriggerPropertyAction"),
    constructor<&TriggerPropertyAction::construct>(0x1003bcc0, "TriggerPropertyAction::TriggerPropertyAction"),
    method<&TriggerPropertyAction::execute>(0x1003bce0, "TriggerPropertyAction::execute"),
    method<&TriggerPropertyAction::list_properties>(0x1003bd10, "TriggerPropertyAction::list_properties"),
    method<&TriggerPropertyAction::describe>(0x1003c0d0, "TriggerPropertyAction::describe"),
    // TicketManAction
    factory<TicketManAction>(0x1003c0f0, "new TicketManAction"),
    constructor<&TicketManAction::construct>(0x1003c320, "TicketManAction::TicketManAction"),
    method<&TicketManAction::execute>(0x1003c340, "TicketManAction::execute"),
    method<&TicketManAction::list_properties>(0x1003c460, "TicketManAction::list_properties"),
    method<&TicketManAction::set_property>(0x1003c730, "TicketManAction::set_property"),
    method<&TicketManAction::describe>(0x1003c790, "TicketManAction::describe"),
    // GiveLootAction
    factory<GiveLootAction>(0x1003c7b0, "new GiveLootAction"),
    constructor<&GiveLootAction::construct>(0x1003c8e0, "GiveLootAction::GiveLootAction"),
    method<&GiveLootAction::execute>(0x1003c900, "GiveLootAction::execute"),
    method<&GiveLootAction::list_properties>(0x1003c9b0, "GiveLootAction::list_properties"),
    method<&GiveLootAction::describe>(0x1003cb00, "GiveLootAction::describe"),
    // GoalAction
    factory<GoalAction>(0x1003cb20, "new GoalAction"),
    constructor<&GoalAction::construct>(0x1003ccd0, "GoalAction::GoalAction"),
    method<&GoalAction::execute>(0x1003ccf0, "GoalAction::execute"),
    method<&GoalAction::list_properties>(0x1003cd10, "GoalAction::list_properties"),
    method<&GoalAction::describe>(0x1003cf50, "GoalAction::describe"),
    // Condition
    factory<Condition>(0x1003cf90, "new Condition"),
    method<&Condition::describe>(0x1003d040, "Condition::describe"),
    // InBuildingCondition
    factory<InBuildingCondition>(0x1003d060, "new InBuildingCondition"),
    constructor<&InBuildingCondition::construct>(0x1003d250, "InBuildingCondition::InBuildingCondition"),
    method<&InBuildingCondition::on_delete>(0x1003d340, "InBuildingCondition::on_delete"),
    method<&InBuildingCondition::holds>(0x1003d3a0, "InBuildingCondition::holds"),
    method<&InBuildingCondition::list_properties>(0x1003d470, "InBuildingCondition::list_properties"),
    method<&InBuildingCondition::describe>(0x1003d790, "InBuildingCondition::describe"),
    // InSectorCondition
    factory<InSectorCondition>(0x1003d7b0, "new InSectorCondition"),
    constructor<&InSectorCondition::construct>(0x1003d9c0, "InSectorCondition::InSectorCondition"),
    method<&InSectorCondition::on_delete>(0x1003dab0, "InSectorCondition::on_delete"),
    method<&InSectorCondition::holds>(0x1003db10, "InSectorCondition::holds"),
    method<&InSectorCondition::list_properties>(0x1003dbc0, "InSectorCondition::list_properties"),
    method<&InSectorCondition::describe>(0x1003df50, "InSectorCondition::describe"),
    // TeamInSectorCondition
    factory<TeamInSectorCondition>(0x1003df70, "new TeamInSectorCondition"),
    method<&TeamInSectorCondition::write_sectors>(0x1003e290, "TeamInSectorCondition::write_sectors"),
    constructor<&TeamInSectorCondition::construct>(0x1003e310, "TeamInSectorCondition::TeamInSectorCondition"),
    method<&TeamInSectorCondition::on_delete>(0x1003e400, "TeamInSectorCondition::on_delete"),
    method<&TeamInSectorCondition::holds>(0x1003e460, "TeamInSectorCondition::holds"),
    method<&TeamInSectorCondition::list_properties>(0x1003e620, "TeamInSectorCondition::list_properties"),
    method<&TeamInSectorCondition::set_property>(0x1003e940, "TeamInSectorCondition::set_property"),
    method<&TeamInSectorCondition::describe>(0x1003e9c0, "TeamInSectorCondition::describe"),
    // FightingCondition
    method<&FightingCondition::read_sectors>(0x1003e1f0, "FightingCondition::read_sectors"),
    factory<FightingCondition>(0x1003f7f0, "new FightingCondition"),
    method<&FightingCondition::write_sectors>(0x1003fab0, "FightingCondition::write_sectors"),
    method<&FightingCondition::read_victims>(0x1003fb30, "FightingCondition::read_victims"),
    method<&FightingCondition::write_victims>(0x1003fbd0, "FightingCondition::write_victims"),
    constructor<&FightingCondition::construct>(0x1003fc60, "FightingCondition::FightingCondition"),
    method<&FightingCondition::on_delete>(0x1003fd50, "FightingCondition::on_delete"),
    method<&FightingCondition::holds>(0x1003fdb0, "FightingCondition::holds"),
    method<&FightingCondition::list_properties>(0x10040030, "FightingCondition::list_properties"),
    method<&FightingCondition::set_property>(0x100405b0, "FightingCondition::set_property"),
    method<&FightingCondition::describe>(0x10040670, "FightingCondition::describe"),
    // WholeTeamInSectorCondition
    factory<WholeTeamInSectorCondition>(0x1003e9e0, "new WholeTeamInSectorCondition"),
    constructor<&WholeTeamInSectorCondition::construct>(0x1003eba0, "WholeTeamInSectorCondition::WholeTeamInSectorCondition"),
    method<&WholeTeamInSectorCondition::holds>(0x1003ebd0, "WholeTeamInSectorCondition::holds"),
    method<&WholeTeamInSectorCondition::list_properties>(0x1003ede0, "WholeTeamInSectorCondition::list_properties"),
    method<&WholeTeamInSectorCondition::set_property>(0x1003efe0, "WholeTeamInSectorCondition::set_property"),
    method<&WholeTeamInSectorCondition::describe>(0x1003f020, "WholeTeamInSectorCondition::describe"),
    // PlayerParamCondition
    factory<PlayerParamCondition>(0x1003f040, "new PlayerParamCondition"),
    constructor<&PlayerParamCondition::construct>(0x1003f300, "PlayerParamCondition::PlayerParamCondition"),
    method<&PlayerParamCondition::holds>(0x1003f320, "PlayerParamCondition::holds"),
    method<&PlayerParamCondition::list_properties>(0x1003f390, "PlayerParamCondition::list_properties"),
    method<&PlayerParamCondition::set_property>(0x1003f740, "PlayerParamCondition::set_property"),
    method<&PlayerParamCondition::describe>(0x1003f7d0, "PlayerParamCondition::describe"),
    // ThingCondition
    factory<ThingCondition>(0x10040690, "new ThingCondition"),
    constructor<&ThingCondition::construct>(0x10040950, "ThingCondition::ThingCondition"),
    method<&ThingCondition::holds>(0x10040980, "ThingCondition::holds"),
    method<&ThingCondition::list_properties>(0x10041a20, "ThingCondition::list_properties"),
    method<&ThingCondition::set_property>(0x10041dd0, "ThingCondition::set_property"),
    method<&ThingCondition::describe>(0x10041e50, "ThingCondition::describe"),
    // BuildingLootedCondition
    factory<BuildingLootedCondition>(0x10041ef0, "new BuildingLootedCondition"),
    constructor<&BuildingLootedCondition::construct>(0x100420e0, "BuildingLootedCondition::BuildingLootedCondition"),
    method<&BuildingLootedCondition::on_delete>(0x100421c0, "BuildingLootedCondition::on_delete"),
    method<&BuildingLootedCondition::holds>(0x10042220, "BuildingLootedCondition::holds"),
    method<&BuildingLootedCondition::list_properties>(0x100422b0, "BuildingLootedCondition::list_properties"),
    method<&BuildingLootedCondition::set_property>(0x100424f0, "BuildingLootedCondition::set_property"),
    method<&BuildingLootedCondition::describe>(0x10042560, "BuildingLootedCondition::describe"),
    // AliveCondition
    factory<AliveCondition>(0x10042580, "new AliveCondition"),
    method<&AliveCondition::read_numbers>(0x10042770, "AliveCondition::read_numbers"),
    method<&AliveCondition::write_numbers>(0x10042790, "AliveCondition::write_numbers"),
    constructor<&AliveCondition::construct>(0x100427b0, "AliveCondition::AliveCondition"),
    method<&AliveCondition::on_delete>(0x100428a0, "AliveCondition::on_delete"),
    method<&AliveCondition::holds>(0x10042900, "AliveCondition::holds"),
    method<&AliveCondition::list_properties>(0x10042990, "AliveCondition::list_properties"),
    method<&AliveCondition::set_property>(0x10042cb0, "AliveCondition::set_property"),
    method<&AliveCondition::describe>(0x10042d30, "AliveCondition::describe"),
    // DeadCondition
    factory<DeadCondition>(0x10042d50, "new DeadCondition"),
    constructor<&DeadCondition::construct>(0x10042e90, "DeadCondition::DeadCondition"),
    method<&DeadCondition::on_delete>(0x10042f80, "DeadCondition::on_delete"),
    method<&DeadCondition::holds>(0x10042fe0, "DeadCondition::holds"),
    method<&DeadCondition::describe>(0x10043070, "DeadCondition::describe"),
    // CupOwnerCondition
    factory<CupOwnerCondition>(0x10043090, "new CupOwnerCondition"),
    constructor<&CupOwnerCondition::construct>(0x10043150, "CupOwnerCondition::CupOwnerCondition"),
    method<&CupOwnerCondition::holds>(0x10043180, "CupOwnerCondition::holds"),
    method<&CupOwnerCondition::describe>(0x100431c0, "CupOwnerCondition::describe"),
    // LootCarrierCondition
    factory<LootCarrierCondition>(0x100431e0, "new LootCarrierCondition"),
    constructor<&LootCarrierCondition::construct>(0x100432a0, "LootCarrierCondition::LootCarrierCondition"),
    method<&LootCarrierCondition::holds>(0x100432d0, "LootCarrierCondition::holds"),
    method<&LootCarrierCondition::describe>(0x100433a0, "LootCarrierCondition::describe"),
    // Editable
    factory<Editable>(0x100433e0, "new Editable"),
    method<&Editable::describe>(0x10043470, "Editable::describe"),
    // GameOverTrigger
    factory<GameOverTrigger>(0x100437a0, "new GameOverTrigger"),
    method<&GameOverTrigger::read_player>(0x10043910, "GameOverTrigger::read_player"),
    method<&GameOverTrigger::write_player>(0x10043990, "GameOverTrigger::write_player"),
    method<&GameOverTrigger::read_lost_message>(0x10043a10, "GameOverTrigger::read_lost_message"),
    method<&GameOverTrigger::write_lost_message>(0x10043a90, "GameOverTrigger::write_lost_message"),
    method<&GameOverTrigger::read_goal>(0x10043b10, "GameOverTrigger::read_goal"),
    method<&GameOverTrigger::write_goal>(0x10043b90, "GameOverTrigger::write_goal"),
    constructor<&GameOverTrigger::construct>(0x10043c10, "GameOverTrigger::GameOverTrigger"),
    constructor<&GameOverTrigger::construct_for>(0x10043c30, "GameOverTrigger::GameOverTrigger"),
    method<&GameOverTrigger::execute>(0x10043c60, "GameOverTrigger::execute"),
    method<&GameOverTrigger::print>(0x10043cc0, "GameOverTrigger::print"),
    method<&GameOverTrigger::list_properties>(0x10043ce0, "GameOverTrigger::list_properties"),
    method<&GameOverTrigger::set_property>(0x10043ff0, "GameOverTrigger::set_property"),
    // BusLeavesTrigger
    factory<BusLeavesTrigger>(0x10044070, "new BusLeavesTrigger"),
    method<&BusLeavesTrigger::write_bus>(0x10044160, "BusLeavesTrigger::write_bus"),
    method<&BusLeavesTrigger::read_bus>(0x10044190, "BusLeavesTrigger::read_bus"),
    constructor<&BusLeavesTrigger::construct_for_bus>(0x100441c0, "BusLeavesTrigger::BusLeavesTrigger"),
    method<&BusLeavesTrigger::execute>(0x10044230, "BusLeavesTrigger::execute"),
    method<&BusLeavesTrigger::after_load>(0x100442f0, "BusLeavesTrigger::after_load"),
    method<&BusLeavesTrigger::print>(0x10044330, "BusLeavesTrigger::print"),
    method<&BusLeavesTrigger::describe>(0x10044350, "BusLeavesTrigger::describe"),
    // OpponentsBeatenTrigger
    factory<OpponentsBeatenTrigger>(0x10044370, "new OpponentsBeatenTrigger"),
    constructor<&OpponentsBeatenTrigger::construct>(0x10044400, "OpponentsBeatenTrigger::OpponentsBeatenTrigger"),
    method<&OpponentsBeatenTrigger::execute>(0x10044420, "OpponentsBeatenTrigger::execute"),
    method<&OpponentsBeatenTrigger::describe>(0x10044500, "OpponentsBeatenTrigger::describe"),
    // TimeLimitTrigger
    factory<TimeLimitTrigger>(0x10044540, "new TimeLimitTrigger"),
    constructor<&TimeLimitTrigger::construct>(0x10044a20, "TimeLimitTrigger::TimeLimitTrigger"),
    method<&TimeLimitTrigger::execute>(0x10044a40, "TimeLimitTrigger::execute"),
    method<&TimeLimitTrigger::title>(0x10044b00, "TimeLimitTrigger::title"),
    method<&TimeLimitTrigger::describe>(0x10044b20, "TimeLimitTrigger::describe"),
    // ScoreLimitTrigger
    factory<ScoreLimitTrigger>(0x100445d0, "new ScoreLimitTrigger"),
    constructor<&ScoreLimitTrigger::construct_for>(0x10044b40, "ScoreLimitTrigger::ScoreLimitTrigger"),
    method<&ScoreLimitTrigger::execute>(0x10044b60, "ScoreLimitTrigger::execute"),
    method<&ScoreLimitTrigger::describe>(0x10044c20, "ScoreLimitTrigger::describe"),
    method<&ScoreLimitTrigger::list_properties>(0x10044c40, "ScoreLimitTrigger::list_properties"),
    method<&ScoreLimitTrigger::set_property>(0x10044d70, "ScoreLimitTrigger::set_property"),
    // StrategicScore
    factory<StrategicScore>(0x10044700, "new StrategicScore"),
    constructor<&StrategicScore::construct>(0x100450b0, "StrategicScore::StrategicScore"),
    method<&StrategicScore::execute>(0x100450d0, "StrategicScore::execute"),
    method<&StrategicScore::describe>(0x10045140, "StrategicScore::describe"),
    // ContestScore
    factory<ContestScore>(0x10044790, "new ContestScore"),
    constructor<&ContestScore::construct_for>(0x10044da0, "ContestScore::ContestScore"),
    method<&ContestScore::execute>(0x10044dc0, "ContestScore::execute"),
    method<&ContestScore::describe>(0x10044e10, "ContestScore::describe"),
    method<&ContestScore::list_properties>(0x10044ee0, "ContestScore::list_properties"),
    method<&ContestScore::set_property>(0x100450a0, "ContestScore::set_property"),
    // TargetScore
    factory<TargetScore>(0x100448b0, "new TargetScore"),
    constructor<&TargetScore::construct>(0x10045160, "TargetScore::TargetScore"),
    method<&TargetScore::on_delete>(0x10045240, "TargetScore::on_delete"),
    method<&TargetScore::execute>(0x100452a0, "TargetScore::execute"),
    method<&TargetScore::describe>(0x100453a0, "TargetScore::describe"),
    method<&TargetScore::list_properties>(0x100453c0, "TargetScore::list_properties"),
    // StadiumScore
    factory<StadiumScore>(0x10045610, "new StadiumScore"),
    constructor<&StadiumScore::construct>(0x100457b0, "StadiumScore::StadiumScore"),
    method<&StadiumScore::on_delete>(0x10045890, "StadiumScore::on_delete"),
    method<&StadiumScore::execute>(0x100458f0, "StadiumScore::execute"),
    method<&StadiumScore::describe>(0x10045a70, "StadiumScore::describe"),
    method<&StadiumScore::list_properties>(0x10045a90, "StadiumScore::list_properties"),
    method<&StadiumScore::set_property>(0x10045ce0, "StadiumScore::set_property"),
    // SurviveTrigger
    factory<SurviveTrigger>(0x10045d70, "new SurviveTrigger"),
    method<&SurviveTrigger::read_won_message>(0x10045ff0, "SurviveTrigger::read_won_message"),
    method<&SurviveTrigger::write_won_message>(0x10046070, "SurviveTrigger::write_won_message"),
    method<&SurviveTrigger::execute>(0x100460f0, "SurviveTrigger::execute"),
    method<&SurviveTrigger::print>(0x100461a0, "SurviveTrigger::print"),
    method<&SurviveTrigger::title>(0x100461c0, "SurviveTrigger::title"),
    method<&SurviveTrigger::describe>(0x100461f0, "SurviveTrigger::describe"),
    method<&SurviveTrigger::list_properties>(0x10046210, "SurviveTrigger::list_properties"),
    method<&SurviveTrigger::set_property>(0x10046610, "SurviveTrigger::set_property"),
    // MenInsideTrigger
    factory<MenInsideTrigger>(0x100466c0, "new MenInsideTrigger"),
    method<&MenInsideTrigger::write_won_message>(0x10046940, "MenInsideTrigger::write_won_message"),
    constructor<&MenInsideTrigger::construct>(0x100469c0, "MenInsideTrigger::MenInsideTrigger"),
    method<&MenInsideTrigger::execute>(0x100469e0, "MenInsideTrigger::execute"),
    method<&MenInsideTrigger::print>(0x10046b20, "MenInsideTrigger::print"),
    method<&MenInsideTrigger::describe>(0x10046b40, "MenInsideTrigger::describe"),
    method<&MenInsideTrigger::list_properties>(0x10046b60, "MenInsideTrigger::list_properties"),
    method<&MenInsideTrigger::set_property>(0x10046f60, "MenInsideTrigger::set_property"),
    // TrainTrigger
    factory<TrainTrigger>(0x10047010, "new TrainTrigger"),
    method<&TrainTrigger::read_passengers>(0x10047290, "TrainTrigger::read_passengers"),
    method<&TrainTrigger::write_passengers>(0x10047310, "TrainTrigger::write_passengers"),
    method<&TrainTrigger::read_team>(0x10047370, "TrainTrigger::read_team"),
    method<&TrainTrigger::write_team>(0x10047400, "TrainTrigger::write_team"),
    constructor<&TrainTrigger::construct>(0x10047940, "TrainTrigger::TrainTrigger"),
    method<&TrainTrigger::on_delete>(0x10047a00, "TrainTrigger::on_delete"),
    constructor<&TrainTrigger::construct_for>(0x10047a60, "TrainTrigger::TrainTrigger"),
    method<&TrainTrigger::list_properties>(0x10047b00, "TrainTrigger::list_properties"),
    method<&TrainTrigger::set_property>(0x10047fe0, "TrainTrigger::set_property"),
    method<&TrainTrigger::title>(0x10048090, "TrainTrigger::title"),
    method<&TrainTrigger::execute>(0x100480b0, "TrainTrigger::execute"),
    method<&TrainTrigger::print>(0x10048140, "TrainTrigger::print"),
    method<&TrainTrigger::describe>(0x10048160, "TrainTrigger::describe"),
    // PlayerBusTrigger
    factory<PlayerBusTrigger>(0x10047480, "new PlayerBusTrigger"),
    constructor<&PlayerBusTrigger::construct>(0x10048180, "PlayerBusTrigger::PlayerBusTrigger"),
    method<&PlayerBusTrigger::execute>(0x100481a0, "PlayerBusTrigger::execute"),
    method<&PlayerBusTrigger::title>(0x100483b0, "PlayerBusTrigger::title"),
    method<&PlayerBusTrigger::print>(0x100483d0, "PlayerBusTrigger::print"),
    method<&PlayerBusTrigger::describe>(0x100483f0, "PlayerBusTrigger::describe"),
    // ConditionTrigger
    factory<ConditionTrigger>(0x10047540, "new ConditionTrigger"),
    method<&ConditionTrigger::write_frequency>(0x10047640, "ConditionTrigger::write_frequency"),
    method<&ConditionTrigger::read_frequency>(0x100476c0, "ConditionTrigger::read_frequency"),
    constructor<&ConditionTrigger::construct>(0x10047740, "ConditionTrigger::ConditionTrigger"),
    constructor<&ConditionTrigger::construct_every>(0x10047770, "ConditionTrigger::ConditionTrigger"),
    method<&ConditionTrigger::print>(0x100477a0, "ConditionTrigger::print"),
    method<&ConditionTrigger::describe>(0x100477c0, "ConditionTrigger::describe"),
    method<&ConditionTrigger::list_properties>(0x100477e0, "ConditionTrigger::list_properties"),
    method<&ConditionTrigger::set_property>(0x10047910, "ConditionTrigger::set_property"),
    // PubMoneyTrigger
    factory<PubMoneyTrigger>(0x10048410, "new PubMoneyTrigger"),
    constructor<&PubMoneyTrigger::construct>(0x100484d0, "PubMoneyTrigger::PubMoneyTrigger"),
    method<&PubMoneyTrigger::execute>(0x10048500, "PubMoneyTrigger::execute"),
    method<&PubMoneyTrigger::describe>(0x10048580, "PubMoneyTrigger::describe"),
    // NoRepairTrigger
    factory<NoRepairTrigger>(0x100485a0, "new NoRepairTrigger"),
    constructor<&NoRepairTrigger::construct>(0x10048700, "NoRepairTrigger::NoRepairTrigger"),
    method<&NoRepairTrigger::on_delete>(0x100487e0, "NoRepairTrigger::on_delete"),
    method<&NoRepairTrigger::execute>(0x10048840, "NoRepairTrigger::execute"),
    method<&NoRepairTrigger::describe>(0x100488d0, "NoRepairTrigger::describe"),
    method<&NoRepairTrigger::list_properties>(0x100488f0, "NoRepairTrigger::list_properties"),
    method<&NoRepairTrigger::set_property>(0x10048c30, "NoRepairTrigger::set_property"),
    // ShoppingEndsTrigger
    factory<ShoppingEndsTrigger>(0x10048cb0, "new ShoppingEndsTrigger"),
    constructor<&ShoppingEndsTrigger::construct>(0x10048df0, "ShoppingEndsTrigger::ShoppingEndsTrigger"),
    method<&ShoppingEndsTrigger::execute>(0x10048e20, "ShoppingEndsTrigger::execute"),
    method<&ShoppingEndsTrigger::describe>(0x10048e80, "ShoppingEndsTrigger::describe"),
    // SpawnInBuildingTrigger
    factory<SpawnInBuildingTrigger>(0x10048ec0, "new SpawnInBuildingTrigger"),
    constructor<&SpawnInBuildingTrigger::construct>(0x10049100, "SpawnInBuildingTrigger::SpawnInBuildingTrigger"),
    method<&SpawnInBuildingTrigger::execute>(0x10049130, "SpawnInBuildingTrigger::execute"),
    method<&SpawnInBuildingTrigger::print>(0x10049190, "SpawnInBuildingTrigger::print"),
    method<&SpawnInBuildingTrigger::describe>(0x100491b0, "SpawnInBuildingTrigger::describe"),
    // SpawnLeaderTrigger
    factory<SpawnLeaderTrigger>(0x100491f0, "new SpawnLeaderTrigger"),
    constructor<&SpawnLeaderTrigger::construct>(0x10049320, "SpawnLeaderTrigger::SpawnLeaderTrigger"),
    method<&SpawnLeaderTrigger::execute>(0x10049340, "SpawnLeaderTrigger::execute"),
    method<&SpawnLeaderTrigger::print>(0x10049390, "SpawnLeaderTrigger::print"),
    method<&SpawnLeaderTrigger::describe>(0x100493b0, "SpawnLeaderTrigger::describe"),
    // TramTrigger
    factory<TramTrigger>(0x100493f0, "new TramTrigger"),
    constructor<&TramTrigger::construct>(0x10049730, "TramTrigger::TramTrigger"),
    method<&TramTrigger::on_delete>(0x10049780, "TramTrigger::on_delete"),
    method<&TramTrigger::title>(0x100497f0, "TramTrigger::title"),
    method<&TramTrigger::execute>(0x10049810, "TramTrigger::execute"),
    method<&TramTrigger::print>(0x10049a20, "TramTrigger::print"),
    method<&TramTrigger::describe>(0x10049a40, "TramTrigger::describe"),
    method<&TramTrigger::list_properties>(0x10049a60, "TramTrigger::list_properties"),
    method<&TramTrigger::set_property>(0x10049f00, "TramTrigger::set_property"),
    // EventItem
    factory<Event>(0x10049fc0, "new Event"),
    method<&Event::on_free>(0x1004b920, "Event::on_free"),
    method<&Event::describe>(0x1004b990, "Event::describe"),
    method<&Event::list_properties>(0x1004ba20, "Event::list_properties"),
    method<&Event::set_property>(0x1004bb50, "Event::set_property"),
    method<&Event::print>(0x1004bbf0, "Event::print"),
    // EnterEvent
    factory<EnterEvent>(0x1004a180, "new EnterEvent"),
    constructor<&EnterEvent::construct>(0x1004bc40, "EnterEvent::EnterEvent"),
    method<&EnterEvent::execute>(0x1004bc70, "EnterEvent::execute"),
    method<&EnterEvent::print>(0x1004bc90, "EnterEvent::print"),
    method<&EnterEvent::describe>(0x1004bcc0, "EnterEvent::describe"),
    // PickLockEvent
    factory<PickLockEvent>(0x1004a340, "new PickLockEvent"),
    constructor<&PickLockEvent::construct>(0x1004bce0, "PickLockEvent::PickLockEvent"),
    method<&PickLockEvent::execute>(0x1004bd10, "PickLockEvent::execute"),
    method<&PickLockEvent::describe>(0x1004bd30, "PickLockEvent::describe"),
    // GoreEvent
    factory<GoreEvent>(0x1004a500, "new GoreEvent"),
    constructor<&GoreEvent::construct>(0x1004bb90, "GoreEvent::GoreEvent"),
    method<&GoreEvent::execute>(0x1004bbd0, "GoreEvent::execute"),
    method<&GoreEvent::describe>(0x1004bc10, "GoreEvent::describe"),
    // WeaponUseEvent
    factory<WeaponUseEvent>(0x1004a7c0, "new WeaponUseEvent"),
    method<&WeaponUseEvent::read_weapon>(0x1004aa40, "WeaponUseEvent::read_weapon"),
    method<&WeaponUseEvent::write_weapon>(0x1004aa70, "WeaponUseEvent::write_weapon"),
    constructor<&WeaponUseEvent::construct>(0x1004bd50, "WeaponUseEvent::WeaponUseEvent"),
    method<&WeaponUseEvent::execute>(0x1004bd90, "WeaponUseEvent::execute"),
    method<&WeaponUseEvent::print>(0x1004bdb0, "WeaponUseEvent::print"),
    method<&WeaponUseEvent::describe>(0x1004bde0, "WeaponUseEvent::describe"),
    method<&WeaponUseEvent::after_load>(0x1004be00, "WeaponUseEvent::after_load"),
    // ImpactEvent
    factory<ImpactEvent>(0x1004aaa0, "new ImpactEvent"),
    method<&ImpactEvent::read_weapon>(0x1004ada0, "ImpactEvent::read_weapon"),
    method<&ImpactEvent::write_weapon>(0x1004add0, "ImpactEvent::write_weapon"),
    constructor<&ImpactEvent::construct>(0x1004be20, "ImpactEvent::ImpactEvent"),
    method<&ImpactEvent::execute>(0x1004be60, "ImpactEvent::execute"),
    method<&ImpactEvent::print>(0x1004be80, "ImpactEvent::print"),
    method<&ImpactEvent::describe>(0x1004beb0, "ImpactEvent::describe"),
    method<&ImpactEvent::after_load>(0x1004bed0, "ImpactEvent::after_load"),
    // HurtEvent
    factory<HurtEvent>(0x1004ae00, "new HurtEvent"),
    constructor<&HurtEvent::construct>(0x1004bef0, "HurtEvent::HurtEvent"),
    method<&HurtEvent::execute>(0x1004bf40, "HurtEvent::execute"),
    method<&HurtEvent::print>(0x1004bf70, "HurtEvent::print"),
    method<&HurtEvent::describe>(0x1004bfa0, "HurtEvent::describe"),
    // GameOverEvent
    factory<GameOverEvent>(0x1004b1c0, "new GameOverEvent"),
    constructor<&GameOverEvent::construct>(0x1004bfc0, "GameOverEvent::GameOverEvent"),
    method<&GameOverEvent::describe>(0x1004c010, "GameOverEvent::describe"),
    // ShowResultEvent
    factory<ShowResultEvent>(0x1004b2f0, "new ShowResultEvent"),
    constructor<&ShowResultEvent::construct>(0x1004c030, "ShowResultEvent::ShowResultEvent"),
    method<&ShowResultEvent::execute>(0x1004c060, "ShowResultEvent::execute"),
    method<&ShowResultEvent::describe>(0x1004c090, "ShowResultEvent::describe"),
    // SetHeightEvent
    factory<SetHeightEvent>(0x1004b4b0, "new SetHeightEvent"),
    constructor<&SetHeightEvent::construct>(0x1004c0b0, "SetHeightEvent::SetHeightEvent"),
    method<&SetHeightEvent::execute>(0x1004c0e0, "SetHeightEvent::execute"),
    method<&SetHeightEvent::describe>(0x1004c150, "SetHeightEvent::describe"),
    // TechLevelEvent
    factory<TechLevelEvent>(0x1004b670, "new TechLevelEvent"),
    constructor<&TechLevelEvent::construct>(0x1004c170, "TechLevelEvent::TechLevelEvent"),
    method<&TechLevelEvent::execute>(0x1004c1a0, "TechLevelEvent::execute"),
    method<&TechLevelEvent::list_properties>(0x1004c200, "TechLevelEvent::list_properties"),
    method<&TechLevelEvent::set_property>(0x1004c420, "TechLevelEvent::set_property"),
    method<&TechLevelEvent::describe>(0x1004c470, "TechLevelEvent::describe"),
    // The plan
    function<&insert>(0x10055200, "insert"),
    function<&cancel_all_but>(0x10055390, "cancel_all_but"),
    function<&remove>(0x10055460, "remove"),
    function<&find_trigger>(0x100554c0, "find_trigger"),
    function<&run_due_events>(0x10055590, "run_due_events"),
    function<&end_mission_later>(0x1004d670, "end_mission_later"),
    function<&end_mission>(0x1004d790, "end_mission"),
    // Functions that the program calls
    plain<&create_trigger>(0x1005dd40, "create_trigger"),
    plain<&delete_trigger>(0x1005e0a0, "delete_trigger"),
    plain<&insert_trigger>(0x1005e0c0, "insert_trigger"),
    plain<&remove_trigger>(0x1005e0e0, "remove_trigger"),
    plain<&plan_size>(0x1005e130, "plan_size"),
    plain<&plan_first_trains_now>(0x1005e140, "plan_first_trains_now"),
};
} // namespace

std::span<const Binding> bindings() { return kBindings; }
void open_editor_lists() {
    open_editor_list<original::kEditorValues, 0x1004b870>();
    open_editor_list<original::kEditorNames, 0x1004b900>();
}
} // namespace hgn::triggers
