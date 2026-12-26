#include "compare/check.h"
// Tasks, propositions and objectives that no recorded mission reaches: the user's own Hooligans.exe (HGN_GAME_DIR) and our functions
// run on the same objects in the game's own levels, and the bridge compares everything that they change.
#include "base/bindings.h"
#include "base/page.h"
#include "base/stream.h"
#include "logic/world.h"
#include "net/bindings.h"
#include "opponents/bindings.h"
#include "opponents/debug_picture.h"
#include "opponents/listeners.h"
#include "opponents/objectives.h"
#include "platform/program.h"
#include "compare/machine.h"
#include "runtime/sync.h"
#include "compare/win32/host.h"
#include <cstdlib>
#include <format>
#include <fstream>
#include <functional>
#include <gtest/gtest.h>
#include <map>
#include <sstream>
using namespace hgn;
using namespace hgn::opponents;
using logic::Logic;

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
    for (int seconds = 0; guest::wait_objects(threads, false, 1000) != 0; ++seconds) ASSERT_TRUE(seconds < 600 && !guest::crashed() && !guest::has_exited());
}
std::map<std::string, addr> g_functions;          // of the rewrite, by the names of the bindings
template <class T = Object> T* make(const std::string& name) { return guest::ptr<T>(guest::call(g_functions.at("new " + name), {})); }
template <class... A> uint32_t method(const char* name, void* object, A... args) { return guest::thiscall(g_functions.at(name), guest::to_guest(object), {uint32_t(args)...}); }
template <class... A> uint32_t virtual_call(void* object, uint32_t slot, A... args) { return port::virtual_call<uint32_t>(object, slot, args...); }
char* text_buffer() { static char* const text = guest::ptr<char>(guest::alloc(8192)); return text; }
char* guest_text(std::string_view s) {
    char* const text = guest::ptr<char>(guest::alloc(s.size() + 16));
    std::memcpy(text, s.data(), s.size());
    return text;
}

template <class T> addr at(const T* p) { return guest::to_guest(p); }

// ---- levels ---------------------------------------------------------------------------------------------
std::string part_of_level(int number, std::string_view part) {
    const char* const dir = std::getenv("HGN_GAME_DIR");
    std::ifstream f(std::filesystem::path(dir) / "level" / std::format("level{}.x13", number), std::ios::binary);
    const std::string all{std::istreambuf_iterator<char>(f), {}};
    const auto number_at = [&](size_t at) { uint32_t v; std::memcpy(&v, all.data() + at, 4); return v; };
    for (size_t at = number_at(4), end = at + number_at(8); at < end; at += 64)
        if (all.data() + at == part) return all.substr(number_at(at + 56), number_at(at + 60));
    return {};
}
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
struct Level {
    Logic* logic = nullptr;
    MasterMind* mind = nullptr;
    NodeList* bots = nullptr;
    std::vector<int32_t> units, police, buildings, vehicles, things;

    explicit Level(int number) {
        guest::call(port::place("logix", 0x1005a2f0), {}); // the loader replaces a simulation that exists
        MemoryStream s(part_of_level(number, "Logix"));
        EXPECT_TRUE(uint8_t(guest::call(port::place("logix", 0x1005a1e0), {guest::to_guest(s.stream)})));
        logic = logic::world();
        if (const std::string own = part_of_level(number, "MasterMind"); !own.empty()) {
            MemoryStream m(own);
            mind = static_cast<MasterMind*>(base::load_object(base::kProgram, m.stream, nullptr));
        }
        if (!mind) mind = guest::ptr<MasterMind>(method("MasterMind::MasterMind", guest::ptr(base::allocate(sizeof(MasterMind)))));
        bots = base::construct_xiii_list(base::kProgram, allocate<NodeList>());
        for (const int32_t player : {2, 3}) {
            Bot* const b = make<Bot>("Bot");
            b->set_id(player);
            b->accept = port::place("logix", 0x1005b690);
            set(b->mind, mind);
            bots->append(b);
        }
        set(mind->bots, bots);
        auto* const knowledge = guest::ptr<KnowledgeListener>(method("KnowledgeListener::KnowledgeListener", guest::ptr(base::allocate(sizeof(KnowledgeListener)))));
        set(knowledge->mind, mind);
        set(knowledge->bots, bots);
        auto* const tasks = guest::ptr<TaskListener>(method("TaskListener::TaskListener", guest::ptr(base::allocate(sizeof(TaskListener)))));
        set(tasks->bots, bots);
        logic::add_listener(logic, knowledge);
        logic::add_listener(logic, tasks);
        logic::announce_everything(logic, logic->listeners.get());
        for (int32_t i = 1; i < mind->things->count; ++i) {
            KnownThing* const t = mind->thing(i);
            if (!t) continue;
            if (as_unit(t)) (t->team() == kPolice ? police : units).push_back(i);
            else if (as_building(t)) buildings.push_back(i);
            else if (as_vehicle(t)) vehicles.push_back(i);
            else things.push_back(i);
        }
        EXPECT_FALSE(units.empty());
    }
    void run(int steps) {
        while (steps--) {
            guest::call(port::place("logix", 0x1005a490), {});
            method("MasterMind::step", mind);
            for (Bot* b = first_of<Bot>(bots); b; b = next_of(b)) virtual_call(b, 64);
        }
    }
};

class Opponents : public testing::Test {
protected:
    static void SetUpTestSuite() {
        const char* const dir = std::getenv("HGN_GAME_DIR");
        if (!dir || !*dir) return;
        guest::use_machine_code();
        guest::install_signal_handlers();
        win32::Options options;
        options.game_dir = dir;
        win32::install(options, g_host);
        platform::provide_exports();              // pictures are plain memory of the game then, which the comparison sees
        net::provide_exports(&platform::post_task);
        std::vector<guest::Module> modules;
        for (const char* const name : {"Logix.dll", "Hooligans.exe"}) {
            std::string error;
            const auto m = guest::load_module(std::filesystem::path(dir) / name, std::string_view(name).ends_with("dll"), error);
            ASSERT_TRUE(m) << error;
            modules.push_back(*m);
        }
        std::vector<port::Binding> library;
        for (const port::Binding& b : base::bindings()) if (b.library) library.push_back(b);
        port::install(library, port::Mode::Check);
        port::install(bindings(), port::Mode::Check);
        for (const port::Binding& b : bindings()) g_functions[b.name] = port::place(b.module, b.at);
        on_guest([&] {
            guest::call(modules[0].entry, {modules[0].base, 1, 1});
            // The heap, the threads, the text of floats and the list for exit() of the program's C library, then its global objects, among them the classes for streams.
            for (const addr prepare : {0x4a1b30u, 0x4a0c90u, 0x4a3eb0u, 0x49d180u, 0x49f910u}) guest::call(port::place("hooligans", prepare), {1});
            guest::call(port::place("hooligans", 0x4a33d0), {port::place("hooligans", 0x528000), port::place("hooligans", 0x52894c)});
        });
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

// ---- objects of any class --------------------------------------------------------------------------------
Texts* texts() {
    auto* const t = static_cast<Texts*>(create_array(original::kCompareTexts));
    return t;
}
void round_trip(Object* o) {
    MemoryStream s({}, 65536);
    EXPECT_TRUE(base::save_object(base::kProgram, static_cast<base::XIIIObject*>(o), s.stream, 0));
    s.stream->seek(0);
    if (Object* const copy = base::load_object(base::kProgram, s.stream, nullptr)) base::destroy_object(copy);
    else ADD_FAILURE() << "cannot be loaded again";
}
std::string numbers(const std::vector<int32_t>& all, size_t from, size_t count) {
    std::string s;
    for (size_t i = from; i < std::min(all.size(), from + count); ++i) s += (s.empty() ? "" : ",") + std::to_string(all[i]);
    return s.empty() ? "0" : s;
}

// ---- tasks ----------------------------------------------------------------------------------------------
std::vector<std::string> task_texts(const Level& l) {
    std::vector<std::string> all{"Wait", "Chant", "Unknown", "Regroup", "Dummy"};
    for (size_t i = 0; i < 4; ++i) {
        const std::string sector = std::to_string(i * 3 + 1), border = std::to_string(i * 5 + 2), enemies = numbers(l.units, i * 6, 4), thing = numbers(l.things, i * 7, 1);
        const std::string house = numbers(l.buildings, i, 1), vehicles = numbers(l.vehicles, i, 2);
        for (const std::string& t : std::vector<std::string>{"Move " + sector, "Drive " + sector + " " + vehicles, "Attack " + enemies, "Attack " + vehicles, "Destroy " + house, "Destroy " + thing + "," + vehicles,
                 "Bomb " + house, "Loot " + sector, "GuardBorder " + border, "PushObstacle " + thing + " 20 30", "PushObstacle " + vehicles + " 40 10", "Enter " + house, "Enter " + vehicles, "Hide " + sector,
                 "Brick " + enemies + " " + thing, "Turret " + thing, "Check " + numbers(l.units, i, 1), "Gas " + enemies, "Rout " + sector + " " + border,
                 "Guard 20 25", "Arrest " + enemies + " " + house, "CordonBorder " + border + " " + sector, "Advance 0 " + border + "," + std::to_string(i * 5 + 3), "Patrol " + sector, "SelfDefence " + enemies})
            all.push_back(t);
    }
    for (const int32_t n : l.buildings) if (KnownBuilding* const b = l.mind->building(n); b->info->building_kind == 3 && b->sector()) all.push_back("Beer 70 " + std::to_string(b->sector_number())); // a pub
    for (const char* const word : {"attack", "Drive", "Guard", "Cordon", "rout", "Advance", "Pushobstacle", "Beer", "Check", "Brick", "Gas", "SelfDefence"}) all.push_back("text:" + std::string(word) + " 1,2 3 4");
    return all;
}
void show(Task* t) {
    virtual_call(t, 59);
    virtual_call(t, 60, text_buffer());
    virtual_call(t, 61, texts(), texts());
    virtual_call(t, 67, text_buffer());
    virtual_call(t, 68);
    method("Task::describe", t, guest::to_guest(text_buffer()));
}
// Text: the class and its values. Everything that crashes the original is left out: it needs an order to do.
void do_task(Level& l, const std::string& text, const std::string& people, int32_t player) {
    SCOPED_TRACE(text);
    const size_t space = text.find(' ');
    const std::string kind = text.substr(0, space);
    const auto make_from_text = [&] { return guest::ptr<Task>(guest::call(g_functions.at("task_from_text"), {guest::to_guest(guest_text(text.starts_with("text:") ? text.substr(5) : text))})); };
    if (!g_functions.contains("new " + kind + "Task")) {
        if (Task* const t = make_from_text()) base::destroy_object(t);
        return;
    }
    Bot* const bot = l.mind->bot(player);
    auto* const t = make<Task>(kind + "Task");
    show(t);
    method("Bot::add", bot, guest::to_guest(t));
    std::istringstream values(people + (space == std::string::npos ? "" : text.substr(space)));
    std::string value;
    for (int32_t place = 0; values >> value; ++place) virtual_call(t, 62, place, guest_text(value));
    if (kind == "GuardBorder") if (auto* const g = static_cast<GuardBorderTask*>(t); const SectorBorder* const b = sectors_of(l.mind->map.get())->border(g->border)) { // only propositions set the sector
        if (!b->left) return (void)method("Bot::remove", bot, guest::to_guest(t));
        g->sector = b->left->id;
    }
    show(t);
    round_trip(t);
    virtual_call(t, 63);
    if (kind == "Beer" && !static_cast<BeerTask*>(t)->leave) return (void)method("Bot::remove", bot, guest::to_guest(t)); // the pub belongs to somebody else
    if (kind == "Gas" && t->commands) virtual_call(t, 65); // makes its order in the first step
    if (kind == "PushObstacle" && !l.mind->thing(static_cast<PushObstacleTask*>(t)->obstacle)) return (void)method("Bot::remove", bot, guest::to_guest(t));
    if (kind == "PushObstacle") for (int i = 0; i < 30 && t->commands; ++i) virtual_call(t, 65), virtual_call(t, 58);
    const bool needs_order = !kind.starts_with("Drive") && kind != "Hide" && kind != "SelfDefence" && kind != "Rout" && kind != "Bomb";
    const auto can_step = [&] { return t->commands && (kind != "Drive" || static_cast<DriveTask*>(t)->rides) && (t->commands->size() || !needs_order); };
    const auto step = [&](int count) {
        for (int i = 0; i < count && can_step(); ++i) {
            virtual_call(t, 65);
            if (can_step()) virtual_call(t, 58);
            if (i % 5 == 0) guest::call(port::place("logix", 0x1005a490), {});
        }
    };
    step(30);
    if (can_step() && t->people()) if (KnownUnit* const u = t->person(0))
        for (const Event e : {Event::Crime, Event::Burglary, Event::Attack, Event::Damage}) virtual_call(t, 66, u, e, l.units[1]);
    step(3);
    virtual_call(t, 64);
    for (int32_t place = 3; place >= 0; --place) for (const char* const v : {"3", "1,2"}) virtual_call(t, 62, place, guest_text(place ? v : people));
    show(t);
    method("Bot::remove", bot, guest::to_guest(t));
}

// ---- propositions ---------------------------------------------------------------------------------------
template <class T, class... A> T* proposition(const char* name, A... values) {
    return guest::ptr<T>(method((std::string(name) + "Proposition::" + name + "Proposition").c_str(), guest::ptr(base::allocate(sizeof(T))), values...));
}
void do_proposition(Level& l, Proposition* p) {
    p->cached_key = 0;
    port::virtual_call<float>(p, 56, 0.5f);
    virtual_call(p, 62);
    virtual_call(p, 64);
    virtual_call(p, 68, text_buffer());
    for (int32_t i = 0; Crew* const c = l.mind->root->crew(i); ++i) {
        Situation* const root = l.mind->root.get();
        const int32_t before = root->count;
        auto* const copy = guest::ptr<Proposition>(method("Proposition::copy", p));
        virtual_call(copy, 67, root, c);
        // A new situation has a crew that owns the proposition. "Check" makes one and does not tell.
        base::destroy_object(root->count > before ? root->last.get() : static_cast<base::XIIINode*>(copy));
    }
    virtual_call(p, 65);
}
void do_propositions(Level& l) {
    const auto list = [&](const std::vector<int32_t>& v, size_t i) { return guest::to_guest(numbers_from_text(guest_text(numbers(v, i, 2)))); };
    const int32_t borders = sectors_of(l.mind->map.get())->borders->size();
    for (int32_t sector = 1; sector < std::min(l.mind->sectors->size(), 30); sector += 2) {
        do_proposition(l, proposition<PatrolProposition>("Patrol", sector));
        do_proposition(l, proposition<GuardProposition>("Guard", sector));
        do_proposition(l, proposition<LootProposition>("Loot", sector));
        do_proposition(l, proposition<MoveProposition>("Move", sector));
        do_proposition(l, proposition<DriveProposition>("Drive", sector, 0));
        do_proposition(l, proposition<DriveProposition>("Drive", sector, list(l.vehicles, 0)));
        do_proposition(l, proposition<BeerProposition>("Beer", sector, std::bit_cast<uint32_t>(0.3f)));
        const Sector* const s = l.mind->sector(sector) ? l.mind->sector(sector)->sector.get() : nullptr;
        for (int32_t i = 0; s && s->borders && i < s->borders->count; ++i) {
            const int32_t border = number_of(s->border(i));
            if (!s->border(i)->left || !s->border(i)->right) continue; // the original needs both sides
            do_proposition(l, proposition<RoutProposition>("Rout", sector, border));
            do_proposition(l, proposition<CordonBorderProposition>("CordonBorder", border, sector));
            do_proposition(l, proposition<GuardBorderProposition>("GuardBorder", border, sector));
        }
    }
    EXPECT_GT(borders, 0);
    do_proposition(l, proposition<ChantProposition>("Chant"));
    do_proposition(l, make<Proposition>("Proposition"));
    do_proposition(l, proposition<WaitProposition>("Wait"));
    for (int32_t i = 0; const Crew* const c = l.mind->root->crew(i); ++i) {
        const int32_t target = i % 5 == 4 ? 9999 : c->id, thing = l.things.empty() ? 0 : l.things[size_t(i) % l.things.size()];
        do_proposition(l, proposition<AttackProposition>("Attack", target));
        do_proposition(l, proposition<GasProposition>("Gas", target));
        do_proposition(l, proposition<ArrestProposition>("Arrest", target, l.buildings.empty() ? 0 : l.buildings[0]));
        do_proposition(l, proposition<BrickProposition>("Brick", target, thing));
        if (l.units.size() > size_t(i) && l.mind->thing(l.units[size_t(i)])->sector()) // the original crashes for a unit outside of all sectors
            do_proposition(l, proposition<CheckProposition>("Check", l.units[size_t(i)]));
        do_proposition(l, proposition<EnterProposition>("Enter", list(l.buildings, size_t(i))));
        do_proposition(l, proposition<DestroyProposition>("Destroy", list(l.vehicles, size_t(i))));
        if (i > 12) break;
    }
}

// ---- objectives -----------------------------------------------------------------------------------------
void do_objective(Level& l, const char* kind, const std::string& four, const std::string& five) {
    SCOPED_TRACE(std::format("{} {} {}", kind, four, five));
    auto* const o = make<Objective>(std::string(kind) + "Objective");
    const auto show = [&] {
        virtual_call(o, 61);
        virtual_call(o, 62, texts(), texts());
        method("Objective::describe_all", o, guest::to_guest(text_buffer()));
    };
    show();
    int32_t place = 0;
    for (const std::string& value : {std::string("77"), std::string("2"), std::string("60"), std::string(""), four, five}) virtual_call(o, 63, place++, guest_text(value));
    show();
    round_trip(o);
    for (Situation* s = l.mind->root.get(); s; s = s->best.get()) {
        const auto value = port::virtual_call<double>(o, 65, s);
        (void)value;
        NodeList* const ideas = guest::ptr<NodeList>(virtual_call(o, 64, s));
        if (ideas) base::destroy_object(ideas);
    }
    virtual_call(o, 63, 4, guest_text("x"));
    base::destroy_object(o);
}
void do_objectives(Level& l) {
    for (size_t i = 0; i < 4; ++i) {
        const std::string sectors = std::format("{}-{}", i * 4 + 1, i * 4 + 4), sector = std::to_string(i * 3 + 1);
        for (const char* const kind : {"Avoid", "Donut", "Party", "Trouble", "Defend", "Money", "Patrol"}) do_objective(l, kind, sectors, "1");
        for (const char* const kind : {"Control", "Destroy", "Enter", "Protect"}) for (const auto* const things : {&l.buildings, &l.vehicles, &l.things}) do_objective(l, kind, numbers(*things, i * 2, 3), "1");
        do_objective(l, "Backup", numbers(l.vehicles, i, 2), "1");
        do_objective(l, "Clear", sectors, sector);
        do_objective(l, "Contain", sector, numbers(l.units, i, 5));
        do_objective(l, "Program", "Pushobstacle 1,2 " + sector + " 6 7 ; Wait; Unknown ;Chant 3", "1");
    }
}
void press_keys(MasterMind* m) {
    auto* const input = guest::ptr<base::XIIIEngine::Input>(guest::alloc(sizeof(base::XIIIEngine::Input)));
    set(m->shown, m->root.get());
    for (const uint32_t flags : {0u, 4u})
        for (const uint32_t key : {0x31u, 0xc0u, 0xbbu, 0xdcu, 0xdcu, 0xbdu, 0xbdu, 0xbdu, 0xdcu, 0x32u, 0x30u, 8u, 0x32u, 0xbbu, 0xddu, 0xdbu, 0x41u, 0x39u, 0x39u, 0x39u, 0xbbu}) {
            input->key = key;
            input->flags = flags;
            virtual_call(m, 31, input);
        }
}

// ---- parts that other functions use ----------------------------------------------------------------------
// The functions that give a floating-point number leave it in the x87 unit.
template <class... A> double real_method(const char* name, void* object, A... args) {
    method(name, object, args...);
    double v;
    asm volatile("fstpl %0" : "=m"(v));
    return v;
}
void use_things(Level& l) {
    MasterMind* const m = l.mind;
    KnowledgeMap* const map = m->map.get();
    auto* const places = guest::ptr<int32_t>(guest::alloc(16));
    const int32_t sectors = std::min(m->sectors->size(), 12);
    for (int32_t i = 0; i < sectors; ++i) {
        KnownSector* const s = guest::ptr<KnownSector>(method("MasterMind::sector", m, i));
        method("MasterMind::sector", m, -1);
        if (!s) continue;
        method("Sector::middle", s->sector.get(), at(places), at(places + 1), at(sectors_of(map)));
        for (int32_t k = 0; k < 3; ++k) {
            method("KnownSector::building", s, k);
            method("KnownSector::vehicle", s, k);
        }
        for (int32_t k = 0; k < sectors; ++k) {
            method("MasterMind::distance", m, i, k);
            real_method("MasterMind::nearness", m, i, k);
            KnownSector* const other = m->sector(k);
            if (!other) continue;
            method("Sector::border_with", s->sector.get(), at(other->sector.get()));
            method("KnownSector::is_beside", s, at(other));
            method("KnownSector::border_with", s, at(other));
            for (const bool by_car : {false, true}) if (Object* const way = guest::ptr<Object>(method("MasterMind::path", m, s->x, s->y, at(other), by_car))) base::destroy_object(way);
        }
    }
    for (int32_t y = -1; y < map->height; y += 13)
        for (int32_t x = -1; x < map->width; x += 11) {
            method("KnowledgeMap::is_free", map, x, y);
            method("MasterMind::thing_on", m, x, y);
            method("MasterMind::sector_at", m, x, y);
        }
    for (int32_t i = 1; i < m->things->count; i += i < 40 ? 1 : 17) {
        KnownThing* const t = guest::ptr<KnownThing>(method("MasterMind::thing", m, i));
        for (const char* const name : {"MasterMind::building", "MasterMind::vehicle", "MasterMind::unit"}) method(name, m, i);
        if (!t) continue;
        method("KnownThing::sector", t);
        method("MasterMind::container_of", m, at(t));
        if (KnownUnit* const u = as_unit(t)) {
            method("KnownUnit::color", u, at(text_buffer()));
            method("KnownUnit::task", u);
        }
        if (KnownContainer* const c = as_container(t)) {
            method("KnownContainer::people", c);
            for (int32_t k = 0; k < 2; ++k) method("KnownContainer::person", c, k);
            for (int32_t k = 0; k < 5; ++k) method("KnownContainer::contains", c, at(m->unit(l.units[size_t(k) % l.units.size()])));
        }
        for (const auto& [name, own] : {std::pair{"KnownThing::KnownThing", sizeof(KnownThing)}, std::pair{"KnownContainer::KnownContainer", sizeof(KnownContainer)}})
            method(name, guest::ptr(guest::alloc(own + 16)), at(t->info.get()));
        if (KnownSector* const s = m->sector(1)) guest::thiscall(g_functions.at("add_trouble"), 0, {at(s), std::bit_cast<uint32_t>(0.25f)});
    }
    auto* const two = guest::ptr<addr>(guest::alloc(8));
    two[0] = at(m->things->at(l.units[0]));
    two[1] = at(m->things->at(l.units[1]));
    for (const char* const name : {"compare_things", "compare_vehicles"}) for (int i = 0; i < 2; ++i) guest::call(g_functions.at(name), {at(two + i), at(two + 1 - i)});
    method("Things::put", m->things.get(), 0, at(two));
    m->things->put(0, nullptr);
    for (int32_t first = 0; first < 32; first += 5) for (int32_t last = first; last < 32; last += 7) {
        guest::thiscall(g_functions.at("bits_between"), 0, {at(two), uint32_t(first), uint32_t(last)});
        two[1] = 0x5a5aa5a5;
        method("clear_bits", two + 1, first, last);
    }
}
void use_crews(Level& l) {
    MasterMind* const m = l.mind;
    Situation* const root = m->root.get();
    for (int32_t i = 0; Crew* const c = root->crew(i); ++i) {
        method("Crew::describe", c, at(text_buffer()));
        for (int32_t sector = 1; sector < 9; ++sector) method("Crew::can_reach", c, sector);
        method("MasterMind::crew", m, i);
        method("MasterMind::crew_with_estimate", m, c->id);
        auto* const copy = guest::ptr<Crew>(method("Crew::Crew(copy)", guest::ptr(base::allocate(sizeof(Crew))), at(c)));
        for (const char* const name : {"Crew::set_team", "Crew::set_x", "Crew::set_y", "Crew::store_sector", "Crew::set_specials", "Crew::set_system_flags"}) method(name, copy, 3);
        for (const char* const name : {"Crew::set_intoxication", "Crew::set_dope", "Crew::set_damage", "Crew::set_speed", "Crew::set_support"}) real_method(name, copy, std::bit_cast<uint32_t>(0.75f));
        base::destroy_object(copy);
    }
    base::destroy_object(make("Crew"));
    for (int32_t player = 0; player < 4; ++player) {
        method("Situation::first_of_player", root, player);
        method("Situation::likeliest", root, player);
        real_method("MasterMind::likelihood", m, player, at(root));
        method("MasterMind::bot", m, player);
        for (int32_t sector = 1; sector < 6; ++sector) {
            real_method("Situation::strength_of", root, sector, player);
            real_method("Situation::strength_of_others", root, sector, player);
            real_method("Situation::trouble_in", root, sector);
        }
    }
    Situation* const s = guest::ptr<Situation>(method("Situation::Situation(parent)", guest::ptr(base::allocate(sizeof(Situation))), at(root)));
    root->append(s);
    method("Situation::next_ply", s);
    method("Situation::set_money", s, at(m->money));
    if (Crew* const c = s->crew(0)) method("Situation::remove_crew", s, at(c));
    base::destroy_object(s);
    base::destroy_object(make("Situation"));

    auto *const one = make<CrewAssignment>("CrewAssignment"), *const all = make<CrewAssignment>("CrewAssignment");
    std::vector<KnownUnit*> people;
    for (const int32_t n : l.units) if (KnownUnit* const u = m->unit(n); u->crew && people.size() < 9) people.push_back(u);
    std::vector<Ptr<CrewAssignment>> before;
    for (KnownUnit* const u : people) before.push_back(u->crew);
    const auto estimate_of = [&](CrewAssignment* c) { c->estimate = m->crew(0)->estimate; };
    estimate_of(one);
    estimate_of(all);
    for (KnownUnit* const u : people) method("CrewAssignment::add", one, at(u));
    method("CrewAssignment::add_all", all, at(one));
    method("CrewAssignment::update", all);
    for (KnownUnit* const u : people) method("CrewAssignment::remove", all, at(u));
    for (size_t i = 0; i < people.size(); ++i) people[i]->crew = before[i];
}
void use_commands(Level& l) {
    MasterMind* const m = l.mind;
    Bot* const bot = m->bot(2);
    method("Bot::map", bot);
    auto* const t = make<Task>("Task");
    method("Bot::add", bot, at(t));
    method("Task::set_property", t, 0, at(guest_text(numbers(l.units, 0, 6))));
    method("Task::start", t);
    KnownUnit* const u = m->unit(l.units[0]);
    const auto give = [&](const std::string& name, auto... values) {
        void* const c = guest::ptr(method(("Command::" + name).c_str(), guest::ptr(base::allocate(64)), at(bot), at(t), values...));
        method("Task::add", t, at(c));
        for (size_t i = 0; i < 3; ++i) method("Command::add", c, at(m->unit(l.units[i])), i % 2);
        method("Command::issue", c);
        for (int32_t i = -1; i < 4; ++i) method("Command::unit", c, i);
        method("Command::remove", c, at(u), 0);
        method("Command::release_all", c);
        virtual_call(c, 27);
        virtual_call(c, 28);
        method("Task::remove", t, at(c));        // and destroys it
    };
    for (const char* const name : {"stop", "chant", "Command"}) give(name);
    for (const char* const name : {"go_to", "run", "patrol", "cordon", "flee", "gas"}) give(name, 20, 25);
    for (const char* const name : {"approach", "attack", "throw_brick", "shoot"}) give(name, at(m->unit(l.units[4])));
    for (const int32_t n : {1, 2, 3}) if (KnownSector* const s = m->sector(n)) {
        give("go_to_sector", at(s));
        give("drive_to_sector", at(s));
    }
    give("go_to_border", at(sectors_of(m->map.get())->border(2)));
    if (!l.buildings.empty()) for (const char* const name : {"loot", "enter", "leave", "burgle", "destroy", "bomb", "throw_molotov"}) give(name, at(m->thing(l.buildings[0])));
    if (!l.vehicles.empty()) {
        KnownThing* const v = m->thing(l.vehicles[0]);
        for (const char* const name : {"enter_vehicle", "leave_vehicle", "attack_vehicle", "destroy", "bomb"}) give(name, at(v));
        give("push", at(v), 2);
    }
    if (!l.things.empty()) give("throw_from_pile", at(m->thing(l.things[0])));
    if (u->crew) method("Task::dismiss", t, at(u));
    method("Bot::remove", bot, at(t));
    guest::call(g_functions.at("find_suit_shop"), {});
    auto* const attack = guest::ptr<AttackTask>(method("AttackTask::AttackTask(values)", guest::ptr(base::allocate(sizeof(AttackTask))), at(numbers_from_text(guest_text(numbers(l.units, 0, 3))))));
    set(attack->bot, bot);
    for (size_t i = 0; i < l.units.size(); i += 3) real_method("AttackTask::threat_of", attack, at(m->thing(l.units[i])));
    for (const int32_t n : l.vehicles) if (KnownThing* const v = m->thing(n); v->info->ground)
        for (uint32_t direction = 0; direction < 8; ++direction) guest::thiscall(g_functions.at("what_blocks"), 0, {at(v), direction, at(v->info->ground.get()), at(m->map.get())});
}
void use_cordons(Level& l) {
    MasterMind* const m = l.mind;
    const Sectors* const all = sectors_of(m->map.get());
    const auto border = [&](const char* name, int32_t i) { return guest::ptr<CordonLine>(method(name, guest::ptr(base::allocate(sizeof(CordonPathNode))), at(all->border(i)))); };
    auto* const t = make<CordonBorderTask>("CordonBorderTask");
    Bot* const bot = m->bot(2);
    method("Bot::add", bot, at(t));
    method("Task::set_property", t, 0, at(guest_text(numbers(l.units, 0, 8))));
    method("Task::start", t);
    std::vector<Cordon*> cordons;
    for (int k = 0; k < 3; ++k) {
        auto* const c = create<Cordon>();
        c->step = 0;
        c->crossed = 0;
        for (int32_t i = 0; i < 5; ++i) c->add_place(t->person((k * 3 + i) % t->people()), float(i) / 5);
        cordons.push_back(c);
    }
    CordonLine* from = nullptr;
    for (int32_t i = 0; i < std::min(all->borders->size(), 14); ++i) {
        CordonLine* const to = border(i % 2 ? "CordonLine::CordonLine" : "CordonPathNode::CordonPathNode", i);
        method("Cordon::lead", cordons[0], at(from), at(to));
        for (int k = 0; k < 12; ++k) {
            method("Cordon::advance", cordons[0], at(bot), at(t));
            real_method("Cordon::readiness", cordons[0]);
            method("Cordon::has_arrived", cordons[0]);
        }
        if (i % 4 == 3) method("Cordon::restart", cordons[0], at(t));
        from = to;
    }
    method("Cordon::take_left", cordons[0], at(cordons[1]));
    method("Cordon::take_right", cordons[0], at(cordons[2]));
    method("CordonPathNode::CordonPathNode(vertices)", guest::ptr(base::allocate(sizeof(CordonPathNode))), at(all->vertex(0)), at(all->vertex(1)));
    method("Bot::remove", bot, at(t));
}
void use_orders(Level& l) {
    MasterMind* const m = l.mind;
    const auto text = [](const char* s) { return at(guest_text(s)); };
    for (const char* const units : {"1,2", "3-60", "x"}) for (int32_t what = 0; what < 6; ++what) method("MasterMind::command_police", m, what, 2, text(units));
    for (int32_t objective = 0; objective < 4; ++objective) for (const char* const value : {"Off", "50", "100"}) for (const int32_t place : {-1, 0, 2, 7}) method("MasterMind::command_objective", m, objective, place, text(value));
    for (const int32_t n : {l.units[0], l.units[2]}) {
        method("MasterMind::add_crime", m, at(m->thing(n)), std::bit_cast<uint32_t>(2.f));
        if (Criminal* const c = m->criminal(n)) guest::thiscall(g_functions.at("Criminal::mark_as_seen"), 0, {at(c)});
    }
    base::destroy_object(make("Criminal"));
    base::destroy_object(make("PoliceTask"));
    for (Node* n = l.logic->listeners->first.get(); n; n = n->next.get()) if (n->table == original::at(TaskListener::kTable))
        for (const std::string& task : std::vector<std::string>{"Pushobstacle " + numbers(l.units, 0, 3) + " " + numbers(l.vehicles, 0, 1) + " 84 66", "Nothing", "Wait 1,2"}) method("TaskListener::task_ordered", n, 2, text(task.c_str()));
    for (Objective* o = first_of<Objective>(m->objectives.get()); o; o = next_of(o)) {
        method("Objective::describe", o, at(text_buffer()));
        method("Objective::get_depends_on", o, at(text_buffer()));
        method("Objective::has_unit", o, l.units[0]);
        real_method("Objective::effort", o, at(m->root.get()));
        for (const float priority : {-1.f, 0.5f}) method("Objective::change_priority", o, std::bit_cast<uint32_t>(priority));
    }
}
// The program can read and write the map as well, although only the simulation does it in the game.
void use_map_files(Level& l) {
    MemoryStream s({}, 1 << 22);
    EXPECT_TRUE(base::save_object(base::kLogic, reinterpret_cast<base::XIIIObject*>(l.mind->map.get()), s.stream, 0));
    s.stream->seek(0);
    Object* const map = base::load_object(base::kProgram, s.stream, nullptr);
    ASSERT_TRUE(map);
    MemoryStream again({}, 1 << 22);
    EXPECT_TRUE(base::save_object(base::kProgram, static_cast<base::XIIIObject*>(map), again.stream, 0));
    base::destroy_object(map);
    for (const char* const name : {"Sector", "Sectors", "KnowledgeMap"}) make(name); // the original cannot destroy them empty
    for (const char* const name : {"Vertex", "SectorBorder", "SectorPath"}) base::destroy_object(make(name));
}
// Each function for a part of the map alone: what one writes, the other one reads.
void use_map_parts(Level& l) {
    MemoryStream file({}, 1 << 22);
    ASSERT_TRUE(base::save_object(base::kLogic, reinterpret_cast<base::XIIIObject*>(l.mind->map.get()), file.stream, 0));
    file.stream->seek(0);
    auto* const map = reinterpret_cast<KnowledgeMap*>(base::load_object(base::kProgram, file.stream, nullptr));
    ASSERT_TRUE(map);
    Sectors* const all = sectors_of(map);         // and now the current ones
    MemoryStream s({}, 1 << 22);
    const auto write_and_read = [&](const std::string& type, const char* part, const void* from, void* to) {
        s.stream->seek(0);
        const bool written = uint8_t(guest::thiscall(g_functions.at(type + "::write_" + part), at(from), {at(s.stream)}));
        s.stream->seek(0);
        const bool read = uint8_t(guest::thiscall(g_functions.at(type + "::read_" + part), at(to), {at(s.stream)}));
        EXPECT_EQ(written, read) << type << " " << part;
        return written;
    };
    auto* const border = make<SectorBorder>("SectorBorder");
    for (int32_t i = 0; i < std::min(all->borders->size(), 40); ++i) {
        const SectorBorder* const b = all->border(i);
        for (const char* const part : {"left", "right", "open", "id"}) EXPECT_TRUE(write_and_read("SectorBorder", part, b, border));
        EXPECT_TRUE(border->left.get() == b->left.get() && border->right.get() == b->right.get() && border->open == b->open && border->id == i);
    }
    s.stream->seek(0);                            // levels of early versions have no names before these values
    for (int i = 0; i < 8; ++i) s.stream->write_integer(uint32_t(i));
    for (const char* const part : {"open", "id"}) {
        s.stream->seek(0);
        method((std::string("SectorBorder::read_") + part).c_str(), border, at(s.stream));
        EXPECT_EQ(s.stream->tell(), 0);
    }
    for (int32_t i = 0; i < std::min(all->sectors->size(), 40); ++i) if (const Sector* const from = all->sector(i)) {
        auto* const to = make<Sector>("Sector");
        EXPECT_TRUE(write_and_read("Sector", "borders", from, to));
        EXPECT_EQ(to->borders ? to->borders->count : -1, from->borders ? from->borders->count : -1);
    }
    auto* const path = make<SectorPath>("SectorPath");
    path->count = 3;
    set(path->steps, guest::ptr<int32_t>(base::allocate(12)));
    for (int i = 0; i < 3; ++i) path->steps.get()[i] = 7 * i;
    for (const bool is_path : {true, false}) {    // early versions had a list of paths here, which is passed over
        s.stream->seek(0);
        if (is_path) EXPECT_TRUE(base::save_object(base::kProgram, reinterpret_cast<base::XIIIObject*>(all->vertices.get()), s.stream, 0));
        else for (int i = 0; i < 8; ++i) s.stream->write_integer(uint32_t(i));
        s.stream->seek(0);
        method("Sector::skip_paths", all->sector(1), at(s.stream));
        EXPECT_EQ(s.stream->tell() != 0, is_path);
    }
    s.stream->seek(0);
    method("SectorPath::write", path, at(s.stream));
    s.stream->seek(0);
    auto* const way = make<SectorPath>("SectorPath");
    method("SectorPath::read", way, at(s.stream));
    EXPECT_TRUE(way->count == 3 && way->steps.get()[2] == 14);

    auto* const other = make<KnowledgeMap>("KnowledgeMap");
    EXPECT_TRUE(write_and_read("KnowledgeMap", "cells", map, other));
    EXPECT_TRUE(other->width == map->width && std::memcmp(other->cells.get(), map->cells.get(), size_t(map->width) * size_t(map->height) * 4) == 0);
    Ptr<Sectors>& current = opponents::variable<Ptr<Sectors>>(original::kSectors);
    for (const char* const part : {"vertices", "sectors", "borders"}) { // in the order of the file: borders need sectors
        set(current, sectors_of(other));
        EXPECT_TRUE(write_and_read("Sectors", part, all, sectors_of(other)));
    }
    EXPECT_EQ(sectors_of(other)->borders->size(), all->borders->size());
    set(opponents::variable<Ptr<Sectors>>(original::kSectorsForPaths), all);
    set(current, make<Sectors>("Sectors"));
    write_and_read("KnowledgeMap", "sectors", map, make<KnowledgeMap>("KnowledgeMap"));
    current = {};                                 // without sectors nothing is written or read
    for (const char* const part : {"left", "right", "open", "id"}) EXPECT_FALSE(write_and_read("SectorBorder", part, all->border(0), border));
}

// ---- the debug picture -----------------------------------------------------------------------------------
// An engine with a font and a level, as far as drawing needs them.
struct Screen {
    using Graphics = base::XIIIGraphicList;
    static inline const addr kEngine = 0x546b18;
    base::XIIIEngine* const engine = room<base::XIIIEngine>();
    base::XIIIGraphicNode* picture;

    template <class T> static T* room() { return guest::ptr<T>(guest::alloc(sizeof(T))); }
    Screen(int32_t width, int32_t height) {
        base::construct_animator(base::kProgram, engine);
        engine->table = base::kProgram.at(base::kProgram.engine);
        guest::ref<addr>(port::place("hooligans", kEngine)) = at(engine);
        set(engine->graphics, base::construct_graphic_list(base::kProgram, room<Graphics>()));
        base::XIIILevel* const level = base::construct_level(base::kProgram, room<base::XIIILevel>());
        set(level->graphics, base::construct_graphic_list(base::kProgram, room<Graphics>()));
        set(engine->level, level);
        auto* const font = room<base::XIIIFontNode>();
        guest::thiscall(port::place("hooligans", 0x4654a0), at(font), {});
        font->height = 12;
        font->space_width = 4;
        font->gap = 1;
        for (int c = '!'; c <= '~'; ++c) {        // each letter with a stroke of its own
            base::XIIIGraphicNode* const letter = add(3 + c % 7, 12, {0, 0, 0});
            letter->create_lock();
            letter->pen_color = 0xffff;
            base::platform::select_pixel_at(letter->canvas, 0, c % 12);
            base::platform::next_line(letter->canvas, 2, 0, letter->pen_color);
            letter->release_lock();
            set(font->letters[c], letter);
        }
        set<base::XIIINode>(engine->font, font);
        picture = add(width, height, {10, 20, 30});
    }
    ~Screen() { guest::ref<addr>(port::place("hooligans", kEngine)) = 0; }
    base::XIIIGraphicNode* add(int32_t w, int32_t h, base::platform::Color color) const {
        auto* const c = room<base::platform::Color>();
        *c = color;
        return engine->graphics->add_filled(w, h, c, false, 0);
    }
    int count_changed() const {                   // pixels that are not like the empty picture, whose last corner nobody draws on
        int n = 0;
        const uint32_t paper = picture->pixel_at(picture->width - 1, picture->height - 1);
        for (int32_t y = 0; y < picture->height; ++y) for (int32_t x = 0; x < picture->width; ++x) n += picture->pixel_at(x, y) != paper;
        return n;
    }
};
void draw_everything(Level& l) {
    MasterMind* const m = l.mind;
    constexpr float kScale = 3;
    // The original draws the path of a crew without looking at the edges and overwrites other memory. Here every path has room: also to
    // the right, where it is moved by twice the number of the crew.
    const Screen screen(int32_t(float(m->map->width) * kScale) + 600, int32_t(float(m->map->height) * kScale) + 200);
    XIIIGraphicNode* const picture = screen.picture;
    guest::call(g_functions.at("set_player_colors"), {});
    auto* const color = Screen::room<base::platform::Color>();
    *color = {200, 100, 50};
    for (const char* const text : {"Hello, world", "~!", " "}) for (const int32_t x : {5, 600, -4}) guest::call(g_functions.at("draw_text"), {at(picture), uint32_t(x), 30, at(guest_text(text)), at(color)});
    EXPECT_GT(screen.count_changed(), 20);
    const auto bits = std::bit_cast<uint32_t>(kScale);
    for (Objective* o = first_of<Objective>(m->objectives.get()); o; o = next_of(o)) if (!o->name) set(o->name, guest_text("nameless")); // the original crashes
    Situation* const root = m->root.get();
    const int before = screen.count_changed();
    for (const Situation* s = root; s; s = s->best.get()) for (int32_t i = 0; Crew* const c = s->crew(i); ++i) {
        ASSERT_LT(c->id, 250);
        method("Crew::draw", c, at(picture), 0, 0, bits);
        method("Crew::draw", c, at(picture), -50, -30, std::bit_cast<uint32_t>(kScale / 2));
    }
    for (int32_t i = 0; Crew* const c = root->crew(i); ++i) { // ways that the crews do not take now
        const auto sector = c->sector;
        const auto destination = c->destination;
        const Ptr<Objects<KnownSector>> path = c->path;
        const KnownSector* const from = c->sector == int16_t(kNoSector) ? nullptr : m->sector(c->sector);
        for (const int32_t to : {1, 5, 9}) if (KnownSector* const s = m->sector(to)) {
            c->destination = decltype(c->destination)(to);
            if (from) c->path = Ptr<Objects<KnownSector>>{method("MasterMind::path", m, from->x, from->y, at(s), 0)};
            method("Crew::draw", c, at(picture), 0, 0, bits);
            c->sector = decltype(c->sector)(kNoSector); // a crew on the way
            method("Crew::draw", c, at(picture), 0, 0, bits);
            c->sector = sector;
            if (from && c->path) base::destroy_object(c->path.get());
        }
        c->destination = destination;
        c->path = path;
    }
    if (root->crew(0)) { EXPECT_GT(screen.count_changed(), before); }
    int32_t& detail = opponents::variable<int32_t>(original::kShownDetail);
    for (const int32_t shown : {0, 1, 2, 3}) for (Situation* s = root; s; s = s->best.get()) {
        detail = shown;
        method("Situation::draw", s, at(picture), 0, 0, bits);
    }
    for (const bool chosen : {false, true}) {
        m->shown = {};
        if (chosen) m->shown = root->best;
        method("MasterMind::draw", m, at(picture), -20, -10, bits);
        for (const int32_t player : {2, 3}) method("Bot::draw", m->bot(player), at(picture), 0, 0, 2, 0);
    }
    m->shown = {};
}

class InLevel : public Opponents, public testing::WithParamInterface<int> {};
TEST_P(InLevel, Plays) {
    play([] {
        Level l(GetParam());
        l.run(400);
        press_keys(l.mind);
        guest::call(g_functions.at("set_player_colors"), {});
        round_trip(l.mind->objectives.get());
        l.run(40);
    });
}
TEST_P(InLevel, Objectives) {
    play([] {
        Level l(GetParam());
        for (int i = 0; i < 6; ++i) {
            do_objectives(l);
            l.run(33);
        }
    });
}
TEST_P(InLevel, Propositions) {
    play([] {
        Level l(GetParam());
        l.run(1);
        do_propositions(l);
        l.run(60);
        do_propositions(l);
    });
}
TEST_P(InLevel, Tasks) {
    play([] {
        Level l(GetParam());
        l.run(20);
        size_t i = 0;
        for (const std::string& text : task_texts(l)) {
            do_task(l, text, numbers(l.units, i % std::max<size_t>(1, l.units.size() - 6), 6), 2);
            if (!l.police.empty()) do_task(l, text, numbers(l.police, i % l.police.size(), 8), 3);
            i += 3;
        }
        l.run(20);
    });
}
TEST_P(InLevel, Parts) {
    play([] {
        Level l(GetParam());
        l.run(20);
        use_things(l);
        use_crews(l);
        use_commands(l);
        use_cordons(l);
        use_orders(l);
        l.run(30);
        use_map_files(l);                         // last: the program takes the sectors that it made last for the current ones
    });
}
TEST_P(InLevel, DebugPicture) {
    play([] {
        Level l(GetParam());
        for (const int steps : {1, 60, 85}) {
            l.run(steps);
            draw_everything(l);
        }
    });
}
TEST_P(InLevel, MapParts) {
    play([] {
        Level l(GetParam());
        l.run(1);
        use_map_parts(l);
    });
}
INSTANTIATE_TEST_SUITE_P(Levels, InLevel, testing::Range(1, 12));
} // namespace
