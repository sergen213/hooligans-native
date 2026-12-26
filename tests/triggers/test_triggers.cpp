#include "compare/check.h"
// Events, conditions and actions that no recorded mission reaches: the user's own Logix.dll (HGN_GAME_DIR) and our functions run on
// the same objects and in the same levels, and the bridge compares everything that they change.
#include "base/bindings.h"
#include "base/object.h"
#include "base/stream.h"
#include "compare/machine.h"
#include "runtime/sync.h"
#include "triggers/arrivals.h"
#include "triggers/bindings.h"
#include "triggers/conditions.h"
#include "compare/win32/host.h"
#include <bit>
#include <cstdlib>
#include <format>
#include <fstream>
#include <functional>
#include <gtest/gtest.h>
#include <map>
using namespace hgn;
using namespace hgn::triggers;
using guest::addr;

namespace {
class NoHost final : public win32::Host {
    void present(const win32::Frame&) override {}
    void set_cursor(uint32_t) override {}
    void warp_mouse(int, int) override {}
    int message_box(std::string_view, std::string_view, uint32_t) override { return 1; }
} g_host;

std::function<void()> g_body;
uint32_t body(uint32_t) { g_body(); return 0; }
void on_guest(std::function<void()> f) {
    g_body = std::move(f);
    static const addr entry = guest::stdcall_thunk<body>("test body");
    const uint32_t threads[] = {guest::create_thread(entry, 0, 0x100000, false, nullptr)};
    ASSERT_EQ(guest::wait_objects(threads, false, 600000), 0u);
}

struct Function { addr at; int slots; };
std::map<std::string, Function> g_functions;      // of the rewrite, by the names of the bindings
std::vector<std::string> names_with(std::string_view part) {
    std::vector<std::string> found;
    for (const auto& [name, f] : g_functions) if (name.contains(part)) found.push_back(name);
    return found;
}
std::string class_of(const std::string& name) { return name.substr(0, name.find("::")); }
Object* make(const std::string& name) { return guest::ptr<Object>(guest::thiscall(g_functions.at("new " + name).at, 0, {})); }

template <class... A> uint32_t virtual_call(void* object, uint32_t slot, A... args) { return port::virtual_call<uint32_t>(object, slot, args...); }
char* text_buffer() { static char* const text = guest::ptr<char>(guest::alloc(1024)); return text; }
char* guest_text(std::string_view s) {
    char* const text = guest::ptr<char>(guest::alloc(s.size() + 16));
    std::memcpy(text, s.data(), s.size());
    return text;
}

// ---- files of the game ----------------------------------------------------------------------------------
std::string level(int number) {
    const char* const dir = std::getenv("HGN_GAME_DIR");
    std::ifstream f(std::filesystem::path(dir) / "level" / std::format("level{}.x13", number), std::ios::binary);
    const std::string all{std::istreambuf_iterator<char>(f), {}};
    const auto number_at = [&](size_t at) { uint32_t v; std::memcpy(&v, all.data() + at, 4); return v; };
    for (size_t at = number_at(4), end = at + number_at(8); at < end; at += 64)
        if (all.substr(at, 6) == std::string("Logix\0", 6)) return all.substr(number_at(at + 56), number_at(at + 60));
    return {};
}
// A stream on a block of its own.
struct MemoryStream {
    base::XIIIMemoryStream* const stream = guest::ptr<base::XIIIMemoryStream>(guest::alloc(sizeof(base::XIIIMemoryStream)));
    explicit MemoryStream(std::string_view content, uint32_t size = 0) {
        base::construct_memory_stream(stream);
        const auto bytes = std::max(uint32_t(content.size()), size);
        void* const block = guest::ptr(guest::alloc(bytes));
        std::memcpy(block, content.data(), content.size());
        stream->open(block, bytes, 1, 1);
    }
};
Logic* load_level(int number) {
    guest::call(port::place("logix", 0x1005a2f0), {}); // the loader replaces a simulation that exists
    const std::string content = level(number);
    EXPECT_FALSE(content.empty()) << number;
    MemoryStream s(content);
    EXPECT_TRUE(uint8_t(guest::call(port::place("logix", 0x1005a1e0), {guest::to_guest(s.stream)})));
    return logic::world();
}
void compute(int steps) { while (steps--) guest::call(port::place("logix", 0x1005a490), {}); }

class Triggers : public testing::Test {
protected:
    static void SetUpTestSuite() {
        const char* const dir = std::getenv("HGN_GAME_DIR");
        if (!dir || !*dir) return;
        guest::use_machine_code();
        guest::install_signal_handlers();
        win32::Options options;
        options.game_dir = dir;
        win32::install(options, g_host);
        std::vector<guest::Module> modules;
        for (const char* const name : {"XIIIGame.dll", "Logix.dll", "XIIIConnection.dll", "Hooligans.exe"}) {
            std::string error;
            const auto m = guest::load_module(std::filesystem::path(dir) / name, std::string_view(name).ends_with("dll"), error);
            ASSERT_TRUE(m) << error;
            modules.push_back(*m);
        }
        std::vector<port::Binding> library;
        for (const port::Binding& b : base::bindings()) if (b.library) library.push_back(b);
        port::install(library, port::Mode::Check);
        port::install(bindings(), port::Mode::Check);
        for (const port::Binding& b : bindings()) g_functions[b.name] = {port::place(b.module, b.at), b.slots};
        on_guest([&] { for (int i = 0; i < 2; ++i) guest::call(modules[size_t(i)].entry, {modules[size_t(i)].base, 1, 1}); });
        loaded_ = true;
    }
    void SetUp() override { if (!loaded_) GTEST_SKIP() << "HGN_GAME_DIR is not set"; }
    void play(std::function<void()> f) {
        on_guest(std::move(f));
        EXPECT_FALSE(guest::has_exited());
        const port::Total t = port::report();
        EXPECT_EQ(t.different, 0u);
        std::printf("%u functions, %u compared up to now\n", t.functions, t.compared);
    }
    static inline bool loaded_ = false;
};

// ---- values in the editor -------------------------------------------------------------------------------
const char* const kTexts[] = {"2", "-1", "0", "3", "1.5", ">", "!=", "g", "x"};
void show(void* event) {
    static addr* const lists = guest::ptr<addr>(guest::alloc(8));
    guest::thiscall(g_functions.at("Event::get_properties").at, guest::to_guest(event), {guest::to_guest(lists), guest::to_guest(lists + 1)});
    virtual_call(event, 37);
    virtual_call(event, slot::Describe, text_buffer());
    virtual_call(event, 32);
    virtual_call(event, 33);
    virtual_call(event, 34, text_buffer());
    virtual_call(event, 35);
}
void set(void* event, int32_t place, const char* text) { virtual_call(event, slot::SetProperty, place, guest_text(text)); }
void change_all(void* event, int32_t first, int32_t last) {
    for (const char* const text : kTexts)
        for (int32_t place = last; place >= first; --place) set(event, place, text);
    show(event);
    set(event, first, "1");
    show(event);
}
void end(void* object) { base::destroy_object(static_cast<Object*>(object)); }

constexpr const char* kEvents[] = {"Event", "EnterEvent", "PickLockEvent", "GoreEvent", "WeaponUseEvent", "ImpactEvent", "HurtEvent", "GameOverEvent", "ShowResultEvent", "SetHeightEvent", "TechLevelEvent",
    "ConditionTrigger", "GameOverTrigger", "BusLeavesTrigger", "OpponentsBeatenTrigger", "SurviveTrigger", "MenInsideTrigger", "TimeLimitTrigger", "ScoreLimitTrigger", "StrategicScore",
    "ContestScore", "TargetScore", "StadiumScore", "TrainTrigger", "TramTrigger", "PlayerBusTrigger", "SpawnInBuildingTrigger", "SpawnLeaderTrigger", "PubMoneyTrigger", "NoRepairTrigger",
    "ShoppingEndsTrigger", "CustomTrigger"};
constexpr const char* kConditions[] = {"alive", "bank robber", "building trashed", "cup owner", "dead", "fighting", "in building", "in sector", "param", "team in sector", "thing status",
    "whole team in sector"};
constexpr const char* kActions[] = {"available", "bot task", "command", "disable", "enable", "fixedidspawn", "insertplan", "lvl5 vehicle spawn", "lvl7 ticketman spawn", "make obj", "ov", "objective",
    "passableborder", "spawn", "stop traffic", "setbankloot", "set player param", "set trigger property", "tram", "train", "victory", "vehicle spawn"};

TEST_F(Triggers, Texts) {
    play([] {
        for (const char* const name : {"to_bool", "to_number", "to_float", "to_comparison", "plan_from_text", "event_from_text"})
            for (const char* const text : {"", "0", "1", " 17", "-3", "+4", "2.5", "-0.125", "1e3", ".5", "x", ">", "<", "!", "=", "a", "b", "c", "e", "g", "h", "l", "s", "99999999999", "1e60", "0x10"}) {
                const auto r = guest::thiscall(g_functions.at(name).at, 0, {guest::to_guest(guest_text(text))});
                if (std::string_view(name) == "to_float") { double v; asm volatile("fstpl %0" : "=m"(v)); }
                (void)r;
            }
        for (const port::Binding& b : bindings())    // two classes have a copy of this one
            for (const char* const text : {"", "a", "e", "g", "h", "l", "s", "x", "y"})
                if (std::string_view(b.name) == "plan_from_text") guest::thiscall(port::place(b.module, b.at), 0, {guest::to_guest(guest_text(text))});
        for (const char* const name : {"show_bool", "show_number", "show_unsigned", "show_float", "sign_of"})
            for (const uint32_t v : {0u, 1u, 2u, 3u, 0x3fc00000u, 0xc2f6e979u})
                if (v < 2 || std::string_view(name) != "show_bool")
                guest::thiscall(g_functions.at(name).at, 0, {v, guest::to_guest(text_buffer())});
    });
}
TEST_F(Triggers, ValuesOfEvents) {
    play([] {
        load_level(1);
        for (const char* const name : kEvents) {
            Object* const e = make(name);
            show(e);
            change_all(e, 1, 9);
            end(e);
        }
        for (int32_t type = 1; type <= 20; ++type) {
            void* const e = guest::ptr(guest::call(g_functions.at("create_trigger").at, {uint32_t(type)}));
            guest::call(g_functions.at("insert_trigger").at, {guest::to_guest(e)});
            set(e, 0, "400");
            show(e);
            guest::call(g_functions.at(type % 2 ? "remove_trigger" : "delete_trigger").at, {guest::to_guest(e)});
            if (type % 2) end(e);
        }
    });
}
CustomTrigger* trigger_with(const char* kind, bool condition) {
    auto* const t = static_cast<CustomTrigger*>(make("CustomTrigger"));
    const int32_t count = condition ? 5 : 6;      // the number of conditions, or with none of them the number of actions
    set(t, count, "1");
    set(t, count + 1, kind);
    return t;
}
void show_part(Object* part) {
    static base::Array* const texts = guest::ptr<base::Array>(guest::alloc(2 * sizeof(base::Array)));
    for (int i = 0; i < 2; ++i) guest::thiscall(g_functions.at("PropertyList::construct_texts").at, guest::to_guest(texts + i), {});
    virtual_call(part, slot::ListProperties, texts, texts + 1);
    guest::thiscall(g_functions.at("PropertyList::grow").at, guest::to_guest(texts), {3});
    for (int i = 0; i < 2; ++i) guest::thiscall(g_functions.at("PropertyList::end_texts").at, guest::to_guest(texts + i), {});
    virtual_call(part, slot::Describe, text_buffer());
}
TEST_F(Triggers, Tools) {
    play([] {
        const auto tool = [](const char* name, std::initializer_list<uint32_t> args) { return guest::thiscall(g_functions.at(name).at, 0, args); };
        for (const uint32_t how : {0u, 1u, 2u, 3u, 4u})
            for (const uint32_t value : {0u, 1u, 2u, uint32_t(-2)})
                for (const float limit : {0.f, 1.f, 1.9f, 2.f, -2.f, -1.5f, 1e6f}) tool("ThingCondition::compare", {value, how, std::bit_cast<uint32_t>(limit)});
        auto* const numbers = guest::ptr<Numbers>(guest::alloc(sizeof(Numbers)));
        logic::initialize(*numbers);
        for (const int32_t count : {0, 1, 9}) {
            numbers->set_count(count);
            for (int32_t i = 0; i < count; ++i) (*numbers)[i] = i * 1000 - 3;
            for (const uint32_t room : {1u, 10u, 100u}) {  // the stream may be too short
                MemoryStream s({}, room);
                tool("write_numbers", {guest::to_guest(s.stream), guest::to_guest(numbers)});
                s.stream->seek(0);
                tool("read_numbers", {guest::to_guest(s.stream), guest::to_guest(numbers)});
                numbers->set_count(count);
            }
        }
        auto* const list = guest::ptr<base::Array>(guest::alloc(sizeof(base::Array)));
        guest::thiscall(g_functions.at("PropertyList::construct_texts").at, guest::to_guest(list), {});
        auto* const texts = guest::ptr<base::Text>(guest::alloc(2 * sizeof(base::Text)));
        texts[0].assign("one");
        texts[1].assign("a longer text for the second place");
        for (int i = 0; i < 20; ++i) guest::thiscall(g_functions.at("PropertyList::append").at, guest::to_guest(list), {guest::to_guest(texts + i % 2)});
        for (int i = 0; i < 4; ++i) guest::call(g_functions.at("PropertyList::compare_texts").at, {guest::to_guest(texts + i % 2), guest::to_guest(texts + i / 2)});
        for (int i = 0; i < 2; ++i) for (const char* const name : {"close_editor_values", "close_editor_names"}) guest::call(g_functions.at(name).at, {});
    });
}
TEST_F(Triggers, Plan) {
    play([] {
        Logic* const l = load_level(1);
        const auto method = [&](const char* name, std::initializer_list<uint32_t> args) { return guest::thiscall(g_functions.at(name).at, guest::to_guest(l), args); };
        const auto plain = [](const char* name, std::initializer_list<uint32_t> args) { return guest::call(g_functions.at(name).at, args); };
        for (const uint32_t steps : {1u, 29u, 30u, 500u, 100u, 300u, 99'999'999u, 100'000'005u, 31u}) {
            CustomTrigger* const t = static_cast<CustomTrigger*>(make("CustomTrigger"));
            method("insert", {guest::to_guest(t), steps});
            set(t, 2, std::to_string(steps).c_str());
            guest::thiscall(g_functions.at("CustomTrigger::enable").at, guest::to_guest(t), {steps % 2});
            guest::thiscall(g_functions.at("Event::is_due").at, guest::to_guest(t), {l->time, 30});
        }
        for (const uint32_t id : {1u, 30u, 500u, 12345u}) method("find_trigger", {id});
        plain("plan_size", {});
        plain("plan_first_trains_now", {});
        method("remove", {method("find_trigger", {500})});
        method("remove", {0});
        plain("delete_trigger", {method("find_trigger", {300})});
        for (int i = 0; i < 65; ++i) { method("run_due_events", {}); ++l->time; }
        method("end_mission_later", {2, 1, 60, 0});
        method("cancel_all_but", {method("find_trigger", {31})});
        method("end_mission", {2, 0, 0});
        for (const char* const name : kConditions) guest::thiscall(g_functions.at("make_condition").at, 0, {guest::to_guest(guest_text(name))});
        for (const char* const name : kActions) guest::thiscall(g_functions.at("make_action").at, 0, {guest::to_guest(guest_text(name))});
        for (const char* const name : {"", "x", "bot", "set", "lvl", "b", "t", "in"})
            for (const char* const maker : {"make_condition", "make_action"}) guest::thiscall(g_functions.at(maker).at, 0, {guest::to_guest(guest_text(name))});
    });
}
TEST_F(Triggers, ValuesOfConditionsAndActions) {
    play([] {
        load_level(1);
        for (const bool condition : {true, false}) {
            for (const char* const kind : condition ? std::span<const char* const>(kConditions) : std::span<const char* const>(kActions)) {
                CustomTrigger* const t = trigger_with(kind, condition);
                show(t);
                ObjectList* const parts = (condition ? t->conditions : t->actions).get();
                EXPECT_EQ(parts->size(), 1) << kind;
                // The original spoils its heap when somebody sets the first value of "fighting".
                show_part((*parts)[0]);
                change_all(t, !condition || std::string_view(kind) == "fighting" ? 8 : 7, 17);
                Object* const part = (*parts)[0];
                for (const char* const text : kTexts) set(part, std::string_view(kind) == "fighting" ? 1 : 0, text), set(part, 2, text);
                show_part(part);
                end(t);
            }
        }
        for (const char* const name : {"Editable", "Condition", "Action"}) {
            show_part(make(name));
            set(make(name), 5, "1");
        }
    });
}

// ---- streams --------------------------------------------------------------------------------------------
std::string numbers_in_file(std::initializer_list<uint32_t> values) {
    std::string s;
    for (const uint32_t v : values) for (int i = 3; i >= 0; --i) s += char(v >> i * 8);
    return s;
}
TEST_F(Triggers, Streams) {
    play([] {
        load_level(1);
        // What a function writes, it reads again; and it copes with levels that do not have the value.
        for (const std::string& name : names_with("::write_")) {
            const Function write = g_functions.at(name);
            const std::string value = name.substr(name.find("::write_") + 8);
            const auto own = g_functions.find(class_of(name) + "::read_" + value);
            const Function read = own != g_functions.end() ? own->second : g_functions.at(names_with("::read_" + value).at(0)); // another class with the same place for it
            Object* const o = make(class_of(name));
            MemoryStream s({}, 4096);
            guest::thiscall(write.at, guest::to_guest(o), {guest::to_guest(s.stream)});
            s.stream->seek(0);
            guest::thiscall(read.at, guest::to_guest(o), {guest::to_guest(s.stream)});
            if (value != "bus" && value != "weapon") guest::thiscall(write.at, guest::to_guest(o), {guest::to_guest(s.stream)}); // those are numbers until everything is loaded
            for (const std::string& content : {numbers_in_file({3, 11, 22, 33, 44, 55, 66, 77, 88}), numbers_in_file({2, 5}), std::string()}) {
                Object* const other = make(class_of(name));
                MemoryStream old(content, 1);
                guest::thiscall(read.at, guest::to_guest(other), {guest::to_guest(old.stream)});
            }
        }
        // Whole objects.
        const auto round = [](Object* o) {
            MemoryStream s({}, 65536);
            EXPECT_TRUE(base::save_object(base::kLogic, static_cast<base::XIIIObject*>(o), s.stream, 0));
            s.stream->seek(0);
            Object* const copy = base::load_object(base::kLogic, s.stream, nullptr);
            EXPECT_TRUE(copy);
            if (copy) end(copy);
            end(o);
        };
        for (const char* const name : kEvents) if (std::string_view(name) != "WeaponUseEvent" && std::string_view(name) != "ImpactEvent") round(make(name));
        for (const bool condition : {true, false})
            for (const char* const kind : condition ? std::span<const char* const>(kConditions) : std::span<const char* const>(kActions)) {
                CustomTrigger* const t = trigger_with(kind, condition);
                for (int32_t place = 20; place >= 8; --place) set(t, place, place % 3 ? "2" : "g");
                round(t);
            }
    });
}

// ---- what they do ---------------------------------------------------------------------------------------
std::vector<int32_t> things_of(Logic* l, std::string_view type) {
    std::vector<int32_t> found;
    for (int32_t i = 1; i < l->thing_count; ++i)
        if (l->thing(i) && base::part_of_class(l->thing(i), type)) found.push_back(i);
    return found;
}
using Values = std::vector<std::string>;
CustomTrigger* trigger_of(bool condition, const char* kind, const Values& values) {
    CustomTrigger* const t = trigger_with(kind, condition);
    int32_t place = condition ? 7 : 8;
    for (const std::string& v : values) {
        // The original crashes when somebody sets the first value of a new "fighting": it writes in front of an empty list as well.
        if (place == 7 && std::string_view(kind) == "fighting") reinterpret_cast<FightingCondition*>((*t->conditions)[0])->least = std::stoi(v);
        else set(t, place, v.c_str());
        ++place;
    }
    return t;
}
void test(Logic* l, const char* kind, const Values& values) {
    CustomTrigger* const t = trigger_of(true, kind, values);
    virtual_call((*t->conditions)[0], slot::Execute, l);
    end(t);
}
void act(Logic* l, const char* kind, const Values& values) {
    CustomTrigger* const t = trigger_of(false, kind, values);
    show(t);
    virtual_call((*t->actions)[0], slot::Execute, l, t);
    end(t);
}
std::string number(const std::vector<int32_t>& of, size_t i = 0) { return of.empty() ? "0" : std::to_string(of[i % of.size()]); }

struct Things { std::vector<int32_t> units, hard, buildings, pubs, cars, trains, baricades; };
Things things_in(Logic* l) {
    return {things_of(l, ".?AVHLUnit@@"), things_of(l, ".?AVHLUnitHardCore@@"), things_of(l, ".?AVHLTBuilding@@"), things_of(l, ".?AVHLTPub@@"), things_of(l, ".?AVHLTCar@@"),
        things_of(l, ".?AVHLTTrain@@"), things_of(l, ".?AVHLTBaricade@@")};
}
void test_conditions(Logic* l, const Things& t) {
    for (size_t i = 0; i < 3; ++i) {
        for (const auto* const kind : {&t.buildings, &t.pubs, &t.cars}) {
            test(l, "in building", {number(*kind, i), "2", number(t.units, i), number(t.hard, i)});
            for (const char* const compared : {"0", "1"}) for (const char* const how : {">", "<", "=", "!"}) test(l, "building trashed", {number(*kind, i), how, compared});
        }
        for (const char* const sector : {"0", "1", "2", "3", "77"}) {
            test(l, "in sector", {sector, "2", number(t.units, i), number(t.hard, i)});
            for (const char* const team : {"1", "2", "3"}) {
                test(l, "team in sector", {team, "1", "1", sector});
                test(l, "whole team in sector", {team, sector});
                test(l, "fighting", {"1", "1", "1", "1", sector, "1"});
            }
        }
        for (const char* const kind : {"alive", "dead"}) {
            test(l, kind, {"1", number(t.units, i)});
            test(l, kind, {"2", number(t.units, i), "99999"});
        }
    }
    for (int32_t which = 0; which <= 36; ++which)
        for (const char* const how : {">", "<", "=", "!"}) {
            for (const char* const player : {"1", "2", "3", "9"}) test(l, "param", {player, std::to_string(which), how, "0"});
            for (const auto* const kind : {&t.units, &t.hard, &t.buildings, &t.pubs, &t.cars, &t.trains}) {
                test(l, "thing status", {number(*kind), std::to_string(which), how, "1.0"});
                test(l, "thing status", {number(*kind, 1), std::to_string(which), how, "0"});
            }
            for (const char* const kind : {"cup owner", "bank robber"}) test(l, kind, {"0", std::to_string(which), how, "0"});
        }
}
void do_actions(Logic* l, const Things& t) {
    for (const char* const text : {"1", "abc"}) {
        act(l, "objective", {"3", "2", text});
        act(l, "bot task", {"2", text});
        act(l, "set trigger property", {"1", "4", text});
        act(l, "disable", {text});
        act(l, "enable", {text});
    }
    for (size_t i = 0; i < 3; ++i) {
        const std::string pub = number(t.pubs, i), building = number(t.buildings, i), unit = number(t.units, i);
        for (const char* const kind : {"1", "2", "7", "8", "9", "10", "12"}) {
            act(l, "available", {pub, "1", kind});
            act(l, "spawn", {"2", building, pub, "2", "1", kind});
            act(l, "fixedidspawn", {"0", "20", "20", "1", kind, "2", "7", "2", "g"});
            act(l, "fixedidspawn", {"1", "2", building, pub, "2", kind, "3", "1", "7", "1", "a"});
            act(l, "command", {"1", "0", "20", "21", "1", kind, "2", "5", "h"});
            act(l, "command", {"1", "1", building, "1", kind, "2", "5", "l"});
        }
        act(l, "command", {"0", "2", unit, "99999", "0", "x"});
        act(l, "command", {"0", "1", unit, "3", "g"});
        act(l, "setbankloot", {unit});
        act(l, "lvl7 ticketman spawn", {"20", "20", building});
        for (const char* const type : {"0", "6", "10"}) act(l, "vehicle spawn", {"Vehicle020-mebus", type, "3", "20", "20", "2", "30", "30", "4", "10", "1", "2", "5", "6"});
    }
    act(l, "vehicle spawn", {"Vehicle020-mebus", "6", "3", "20", "20", "2", "30", "30", "0", "0", "0", "0"});
    for (const char* const type : {"0", "2"}) act(l, "lvl5 vehicle spawn", {"Vehicle020-mebus", type, "3", "20", "20", "2", "30", "30", "4", "10", "1", "2", "1", "2"});
    for (size_t i = 0; i < 4; ++i) {
        act(l, "train", {number(t.trains, i), number(t.buildings), "2", "2", "2", "1", "2"});
        act(l, "tram", {number(t.cars, i), "0", "3", "1", "2", "1", "10", "20", "20", "30", "30"});
    }
    act(l, "make obj", {"10", "10", "2", "1", "Vehicle020-mebus"});
    act(l, "insertplan", {"40", "b"});
    act(l, "insertplan", {"0", "c"});
    act(l, "insertplan", {"0", ""});
    for (const char* const v : {"1", "2", "3"}) {
        act(l, "passableborder", {v, "1"});
        act(l, "passableborder", {v, "0"});
        act(l, "stop traffic", {v});
        act(l, "set player param", {v, "1", "100", "1"});
        act(l, "set player param", {v, "13", "7", "0"});
        act(l, "ov", {v, "1"});
    }
}
void run_events(Logic* l, const Things& t) {
    for (const char* const name : kEvents) {
        if (std::string_view(name) == "WeaponUseEvent" || std::string_view(name) == "ImpactEvent" || std::string_view(name).contains("GameOverEvent") || std::string_view(name) == "ShowResultEvent") continue; // they need a player or a weapon
        for (const auto* const kind : {&t.trains, &t.cars, &t.buildings, &t.pubs, &t.units}) {
            if (std::string_view(name).starts_with("Spawn") && ((kind != &t.buildings && kind != &t.pubs) || kind->empty())) continue; // the original needs a building
            for (int32_t i = 1; i <= 3; ++i) if (Player* const player = l->player(i)) player->set(Param::Outcome, logic::outcome::kOpen); // the original needs one that still plays
            Object* const e = make(name);
            if (std::string_view(name).starts_with("Spawn")) { // the editor does not show these
                auto* const spawn = static_cast<SpawnInBuildingTrigger*>(e);
                spawn->building = kind->empty() ? 0 : (*kind)[0];
                spawn->owner = spawn->kind = 2;
                if (std::string_view(name) == "SpawnLeaderTrigger") static_cast<SpawnLeaderTrigger*>(spawn)->name.value = guest::to_guest(guest_text("Somebody"));
            }
            if (std::string_view(name).ends_with("Trigger") || std::string_view(name).ends_with("Score"))
                for (int32_t place = 2; place < 6; ++place) {
                    const bool team = place == 3 || (place == 2 && base::object_cast<GameOverTrigger>(e)) || std::string_view(name).ends_with("Score"); // the original needs a player that exists
                    set(e, place, team ? "2" : number(*kind).c_str());
                }
            virtual_call(e, 31);
            virtual_call(e, 36);
            if (!std::string_view(name).starts_with("PlayerBus")) virtual_call(e, slot::Execute, l);
            guest::thiscall(g_functions.at("insert").at, guest::to_guest(l), {guest::to_guest(e), 1u + uint32_t(kind - &t.units + 8) % 40});
        }
    }
}
void constructors(Logic* l, const Things& t) {
    for (const port::Binding& b : bindings()) {
        const std::string name = b.name;
        if (name != class_of(name) + "::" + class_of(name)) continue;
        for (const uint32_t first : {1u, 2u}) {
            const addr o = guest::alloc(256);
            std::array<uint32_t, 8> a{first, 0x3f000000, 3, 4, 5, 6, 7, 8};
            if (name.starts_with("BusLeaves")) a[0] = t.cars.empty() ? 0 : guest::to_guest(find_car(l, t.cars[0]));
            port::invoke(port::place(b.module, b.at), o, std::span(a.data(), size_t(b.slots)), false);
        }
    }
}
void use_weapons(Logic* l, const Things& t) {
    const auto shoot = [&](auto* e, uint32_t weapon) {
        e->weapon.value = weapon;                 // its number, as a loaded event has it
        e->unit = t.units[0];
        e->x = l->thing(t.units[1])->info->x;
        e->y = l->thing(t.units[1])->info->y;
        virtual_call(e, 36);
        if (e->weapon) virtual_call(e, slot::Execute, l);
    };
    for (uint32_t weapon = 0; weapon < 80; ++weapon) {
        shoot(static_cast<WeaponUseEvent*>(make("WeaponUseEvent")), weapon);
        shoot(static_cast<ImpactEvent*>(make("ImpactEvent")), weapon);
    }
}
class InLevel : public Triggers, public testing::WithParamInterface<int> {};
TEST_P(InLevel, ConditionsAndActions) {
    play([] {
        Logic* const l = load_level(GetParam());
        const Things t = things_in(l);
        test_conditions(l, t);
        compute(40);
        do_actions(l, t);
        test_conditions(l, things_in(l));
        constructors(l, t);
        use_weapons(l, t);
        compute(200);
        run_events(l, t);
        compute(100);
        for (const char* const player : {"2", "1"}) {
            act(l, "victory", {player, player});
            compute(70);
        }
    });
}
INSTANTIATE_TEST_SUITE_P(Levels, InLevel, testing::Range(1, 12));
} // namespace
