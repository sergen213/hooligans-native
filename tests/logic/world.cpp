#include "compare/check.h"
#include "world.h"
#include "logic/vehicles.h"
#include "logic/plans.h"
#include "logic/world.h"
#include <algorithm>

namespace hgn::logic::test {
namespace {
NoHost g_host;
std::function<void()> g_body;
uint32_t body(uint32_t) { g_body(); return 0; }
void on_guest(std::function<void()> f) {
    g_body = std::move(f);
    static const addr entry = guest::stdcall_thunk<body>("test body");
    const uint32_t threads[] = {guest::create_thread(entry, 0, 0x100000, false, nullptr)};
    ASSERT_EQ(guest::wait_objects(threads, false, 600000), 0u);
}

// A listener whose functions write their arguments into the memory of the game, where the comparison sees them.
struct Diary { uint32_t count, words[4096]; };
Diary* diary() { static Diary* const d = memory<Diary>(); return d; }
void write(uint32_t v) { diary()->words[diary()->count++ % 4096] = v; }
uint32_t sum_of(const char* text) {               // two versions may have the text at different places
    uint32_t sum = 0;
    while (text && *text) sum = sum * 31 + uint8_t(*text++);
    return sum;
}
uint32_t hear_text1(uint32_t a, const char* text) { write(57); write(a); write(sum_of(text)); return 0; }
uint32_t hear_action(uint32_t thing, const uint32_t* step) { write(58); write(thing); for (int i = 0; i < 4; ++i) write(step[i]); return 0; }
uint32_t hear_result(uint32_t player, bool won, uint32_t params) { write(67); write(player); write(won); write(params); return 0; } // the other bytes of a truth value are never set
uint32_t hear_countdown(uint32_t player, uint32_t steps, const char* text) { write(68); write(player); write(steps); write(sum_of(text)); return 0; }
template <uint32_t kSlot> uint32_t hear1(uint32_t a) { write(kSlot); write(a); return 0; }
template <uint32_t kSlot> uint32_t hear2(uint32_t a, uint32_t b) { write(kSlot); write(a); write(b); return 0; }
template <uint32_t kSlot> uint32_t hear3(uint32_t a, uint32_t b, uint32_t c) { hear2<kSlot>(a, b); write(c); return 0; }
template <uint32_t kSlot> uint32_t hear4(uint32_t a, uint32_t b, uint32_t c, uint32_t d) { hear3<kSlot>(a, b, c); write(d); return 0; }
template <uint32_t kSlot> uint32_t hear5(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e) { hear4<kSlot>(a, b, c, d); write(e); return 0; }
Node* make_listener() {
    static const addr table = [] {
        const addr t = guest::alloc(72 * 4);
        Node* const model = base::construct_xiii_node(base::kLogic, memory<Node>());
        std::memcpy(guest::ptr(t), guest::ptr(model->table), 56 * 4);
        addr* const own = guest::ptr<addr>(t);
        // The bridge may repeat these functions: they change only the memory of the game. "HeapSize" is a name that it knows as harmless.
        own[56] = guest::stdcall_thunk<hear1<56>>("HeapSize");
        own[57] = own[71] = guest::stdcall_thunk<hear_text1>("HeapSize");
        own[58] = guest::stdcall_thunk<hear_action>("HeapSize");
        own[59] = guest::stdcall_thunk<hear2<59>>("HeapSize");
        own[60] = guest::stdcall_thunk<hear2<60>>("HeapSize");
        own[61] = guest::stdcall_thunk<hear4<61>>("HeapSize");
        own[62] = guest::stdcall_thunk<hear3<62>>("HeapSize");
        own[63] = guest::stdcall_thunk<hear4<63>>("HeapSize");
        own[64] = guest::stdcall_thunk<hear4<64>>("HeapSize");
        own[65] = guest::stdcall_thunk<hear3<65>>("HeapSize");
        own[66] = guest::stdcall_thunk<hear5<66>>("HeapSize");
        own[67] = guest::stdcall_thunk<hear_result>("HeapSize");
        own[68] = guest::stdcall_thunk<hear_countdown>("HeapSize");
        own[69] = guest::stdcall_thunk<hear2<69>>("HeapSize");
        own[70] = guest::stdcall_thunk<hear3<70>>("HeapSize");
        return t;
    }();
    Node* const listener = base::construct_xiii_node(base::kLogic, memory<Node>());
    listener->table = table;
    return listener;
}
} // namespace

Logic* load_level(int number) {
    guest::call(port::place("logix", 0x1005a2f0), {}); // the loader replaces a simulation that exists
    const std::string content = level(number);
    EXPECT_FALSE(content.empty()) << number;
    MemoryStream s(content);
    EXPECT_TRUE(uint8_t(guest::call(port::place("logix", 0x1005a1e0), {guest::to_guest(s.stream)})));
    diary();
    run("LogicListener", 0, make_listener());
    return world();
}
// The tests take things away between two steps. In the game that happens inside a step, and units look around before they think; the original crashes when
// a unit was attacked by, or sees, something that is gone.
void forget_lost_things() {
    Logic* const l = world();
    for (Unit* const u : Things(l).units) {
        Brain& b = u->brain;
        for (int32_t i = b.in_sight.count; i--;) if (!l->thing(b.in_sight[i])) b.in_sight.remove(i, 1, 4);
        Notice* const all = b.notices.get();
        b.notice_count = uint8_t(std::remove_if(all, all + b.notice_count, [&](const Notice& n) { return n.what == 3 && !l->thing(n.thing); }) - all);
    }
}
void add_missing_players() {                      // the original does not ask whether the owner of a unit plays
    Logic* const l = world();
    for (Unit* const u : Things(l).units) if (u->owner() > 0 && !l->player(u->owner())) add_player(l, u->owner());
}
void compute(int steps) {
    forget_lost_things();
    while (steps--) {
        for (Unit* const u : Things(world()).units) // the original crashes when somebody destroyed the barricade that he pushes
            for (Plan* p = &u->plan.current(); p; p = p->next.get()) if (Action(p->action) == Action::Baricade && !world()->thing(p->target)) p->target = u->info->number;
        guest::call(port::place("logix", 0x1005a490), {});
    }
}

std::vector<Thing*> Things::of(Logic* l, Class c) {
    std::vector<Thing*> found;
    for (int32_t i = 1; i < l->things->size(); ++i) if (Thing* const t = l->thing(i); t && cast(t, c)) found.push_back(t);
    return found;
}
Things::Things(Logic* l) {
    for (int32_t i = 1; i < l->things->size(); ++i) {
        Thing* const t = l->thing(i);
        if (!t) continue;
        all.push_back(t);
        if (auto* const c = as<ContainerThing>(t)) containers.push_back(c);
        if (as<Building>(t)) buildings.push_back(as<ContainerThing>(t));
        if (auto* const u = as<Unit>(t); u && u->info->status & status::kAlive) {
            units.push_back(u);
            if (as<HardCore>(t)) men.push_back(u);
            if (as<Leader>(t)) leaders.push_back(u);
            if (as<Police>(t)) officers.push_back(u);
        }
    }
}

void LogicTest::SetUpTestSuite() {
    if (const char* const seed = std::getenv("HGN_TEST_SEED")) g_random.seed(uint32_t(std::atoi(seed))); // other choices than usual
    const char* const dir = std::getenv("HGN_GAME_DIR");
    if (loaded_ || !dir || !*dir) return;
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
    base::reserve_texts();
    std::vector<port::Binding> library;
    for (const port::Binding& b : base::bindings()) if (b.library) library.push_back(b);
    port::install(library, port::Mode::Check);
    port::install(bindings(), port::Mode::Check);
    for (const port::Binding& b : bindings()) g_functions.emplace(b.name, b);
    on_guest([&] { for (int i = 0; i < 2; ++i) guest::call(modules[size_t(i)].entry, {modules[size_t(i)].base, 1, 1}); });
    loaded_ = true;
}
void LogicTest::play(std::function<void()> f) {
    on_guest(std::move(f));
    EXPECT_FALSE(guest::has_exited());
    const port::Total t = port::report();
    static uint32_t before = 0;                   // the report counts all tests up to now
    EXPECT_EQ(t.different, before);
    before = t.different;
    std::printf("%u functions, %u compared up to now\n", t.functions, t.compared);
}

ThingInfo* spawn(const char* name, int32_t x, int32_t y, uint32_t direction, int32_t owner) { return run_for<ThingInfo>("CreateThing", 0, guest_text(name), x, y, 0, direction, owner); }
Place free_place() {
    const KnowledgeMap& cells = *world()->map->strategy;
    for (;;) {
        const Place p{roll(8, cells.width - 9), roll(8, cells.height - 9)};
        bool open = true;
        for (int32_t dx = -3; dx <= 3; ++dx) for (int32_t dy = -3; dy <= 3; ++dy) open &= !cells.is_blocked(p.x + dx, p.y + dy) && !cells.thing(p.x + dx, p.y + dy);
        if (open || roll(0, 400) == 0) return p;
    }
}
// The conductor of a train has taken its place in the list of things.
Thing* thing_of(const ThingInfo* i) {
    Thing* const t = i ? world()->thing(i->number) : nullptr;
    if (!t || t->info.get() == i) return t;
    return &static_cast<Car*>(reinterpret_cast<TrainConductor*>(reinterpret_cast<uint8_t*>(t) - offsetof(TrainConductor, unit))->vehicle.get())->thing;
}
std::string text_of(Thing* t) {
    char* const out = memory<char>(512);
    port::virtual_call<void>(t, 82, out);
    return out;
}

} // namespace hgn::logic::test
