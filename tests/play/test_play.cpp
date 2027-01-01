#include "compare/check.h"
// What the player sees of a mission: the user's own program (HGN_GAME_DIR) and our functions run in the same made-up missions, and the
// bridge compares everything that they change. Here is what recorded missions do not reach.
#include "base/bindings.h"
#include "base/random.h"
#include "logic/bindings.h"
#include "logic/classes.h"
#include "logic/info.h"
#include "logic/units.h"
#include "match/bindings.h"
#include "match/session.h"
#include "net/bindings.h"
#include "platform/drive.h"
#include "platform/events.h"
#include "play/arrays.h"
#include "play/bindings.h"
#include "play/effects.h"
#include "play/game.h"
#include "play/listener.h"
#include "play/loading.h"
#include "play/panels.h"
#include "play/popup.h"
#include "play/resources.h"
#include "play/running.h"
#include "play/shop_fronts.h"
#include "play/sounds.h"
#include "play/tiles.h"
#include "play/world.h"
#include "compare/machine.h"
#include "runtime/internal.h"
#include "runtime/sync.h"
#include "screens/menu.h"
#include "ui/bindings.h"
#include "ui/body.h"
#include "ui/effects.h"
#include "ui/media.h"
#include "ui/selector.h"
#include "compare/win32/host.h"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <gtest/gtest.h>
#include <map>
#include <random>
#include <set>
#include <unistd.h>
using namespace hgn;
using namespace hgn::play;
using port::addr;

namespace {
class NoHost final : public win32::Host {
    void present(const win32::Frame&) override {}
    void set_cursor(uint32_t) override {}
    void warp_mouse(int, int) override {}
    int message_box(std::string_view, std::string_view, uint32_t) override { return 1; }
} g_host;
std::function<void()> g_body;
uint32_t body_of_thread(uint32_t) { g_body(); return 0; }
void on_guest(std::function<void()> f) {
    g_body = std::move(f);
    static const addr entry = guest::stdcall_thunk<body_of_thread>("test body");
    const uint32_t threads[] = {guest::create_thread(entry, 0, 0x100000, false, nullptr)};
    ASSERT_EQ(guest::wait_objects(threads, false, 120000), 0u);
}
const port::Binding* binding(const std::string& name) {
    static const auto table = [] {
        std::map<std::string, const port::Binding*> t;
        for (const port::Binding& b : play::bindings()) t.emplace(b.name, &b);
        return t;
    }();
    const auto found = table.find(name);
    if (found == table.end()) { ADD_FAILURE() << "no function " << name; std::abort(); }
    return found->second;
}
uint32_t x87_depth() {                            // values on the stack of the x87 processor
    uint32_t state[7];
    asm volatile("fnstenv %0; fldenv %0" : "=m"(state));
    uint32_t used = 0;
    for (int i = 0; i < 8; ++i) used += (state[2] >> 2 * i & 3) != 3;
    return used;
}
struct Watch {                                    // a function without a declared result that leaves one there makes later comparisons of numbers fail
    const std::string& name;
    uint32_t before = x87_depth();
    ~Watch() { EXPECT_EQ(x87_depth(), before) << name << " returns a float"; }
};
template <class R = void, class... A> R run(const std::string& name, A... arguments) { // the function at its place in the program
    static const bool trace = std::getenv("HGN_TEST_TRACE");
    if (trace) std::fprintf(stderr, "%s\n", name.c_str());
    const port::Binding* const b = binding(name);
    const Watch watch{name};
    return port::Original<R(A...)>::call(port::place(b->module, b->at), b->convention, arguments...);
}

std::mt19937 g_random;
int32_t pick(int32_t from, int32_t to) { return from + int32_t(g_random() % uint32_t(to - from + 1)); }
bool flip() { return g_random() % 2; }
float share() { return float(pick(-1, 5)) * 0.25f; }

template <class T> T* room() { return guest::ptr<T>(guest::alloc(sizeof(T))); }
template <class T, T* (*Construct)(T*)> T* make() { return Construct(room<T>()); }
char* chars(const char* text) {
    char* const p = guest::ptr<char>(guest::alloc(std::strlen(text) + 1));
    std::strcpy(p, text);
    return p;
}
Color* color(uint8_t blue, uint8_t green, uint8_t red) {
    Color* const c = room<Color>();
    *c = {blue, green, red};
    return c;
}
XIIIGraphicNode* canvas(int32_t w, int32_t h) { // with pixels
    XIIIGraphicNode* const g = the_engine()->graphics->add_filled(w, h, color(uint8_t(pick(0, 255)), uint8_t(pick(0, 255)), 77), false, 0);
    return g;
}
addr code(std::initializer_list<uint8_t> bytes) { // a function of the processor, which counts as original code
    static addr page = guest::alloc_pages(4096, true), used = 0;
    const addr at = page + used;
    std::ranges::copy(bytes, guest::ptr<uint8_t>(at));
    used += uint32_t(bytes.size() + 15) & ~15u;
    return at;
}
addr answer(uint8_t value, uint8_t arguments = 0) { return code({0xb8, value, 0, 0, 0, 0xc2, uint8_t(arguments * 4), 0}); }
addr table_of(const char* class_name) {           // the virtual table of a class of Logix.dll
    constexpr addr kFrom = 0x10001000, kTo = 0x10110000;
    const std::string_view name = class_name;
    static const addr base = port::place("logix", kFrom) - kFrom;
    const auto find = [](addr value, addr from) {
        for (addr a = from; a < base + kTo; a += 4) if (guest::ref<addr>(a) == value) return a;
        return addr(0);
    };
    for (addr a = base + kFrom; a < base + kTo; a += 4) {
        if (std::memcmp(guest::ptr<char>(a), name.data(), name.size() + 1)) continue;
        for (addr locator = find(a - 8, base + kFrom); locator; locator = find(a - 8, locator + 4))
            if (const addr place = find(locator - 12, base + kFrom); place && guest::ref<uint32_t>(locator - 12) == 0) return place + 4;
    }
    ADD_FAILURE() << "no class " << class_name;
    return 0;
}

struct VehicleInfo : logic::ContainerInfo { int32_t driver; };
struct World {
    static constexpr int32_t kWidth = 30, kHeight = 25; // tiles
    XIIIEngine* engine = room<XIIIEngine>();
    MissionLevel* level;
    MissionFiles* files;
    SoundController* sounds;
    std::vector<play::Thing*> things;

    explicit World(uint32_t seed) {
        g_random.seed(seed);
        base::Random(kProgram).seed(seed * 77 + 1);
        construct_animator(kProgram, engine);
        engine->table = kProgram.at(kProgram.engine);
        engine->frames_per_pulse = 24;
        engine->pulse_duration = 1000;
        engine->screen_width = 800;
        engine->screen_height = 600;
        engine->animating = true;
        guest::ref<addr>(0x546b18) = guest::ref<addr>(0x545210) = guest::to_guest(engine);
        engine->mice.value = guest::to_guest(make<XIIIList, mouse::construct_list>());
        engine->retired.value = guest::to_guest(construct_xiii_list(kProgram, room<XIIIList>()));
        engine->graphics.value = guest::to_guest(construct_graphic_list(kProgram, room<XIIIGraphicList>()));

        level = run<MissionLevel*>("HGHooliganzLevel::HGHooliganzLevel", room<MissionLevel>());
        static const addr table = [] {
            constexpr uint32_t kSlots = MissionLevel::kMissionLevelSlots;
            static const float volume = 0.75f;
            auto* const own = guest::ptr<addr>(guest::alloc((kSlots + 1) * 4));
            std::memcpy(own, guest::ptr<addr>(port::place("hooligans", tables::kMissionLevel) - 4), (kSlots + 1) * 4);
            const auto set = [own](uint32_t slot, addr function) { own[slot + 1] = function; };
            auto* const number = room<float>();
            *number = volume;
            const addr at = guest::to_guest(number);
            set(MissionLevel::kClickGround, answer(1, 3));
            set(MissionLevel::kClickThing, answer(1, 2));
            set(MissionLevel::kHover, answer(1, 2));
            set(MissionLevel::kSelectRectangle, answer(1, 5));
            set(MissionLevel::kShowsShadows, answer(1));
            set(MissionLevel::kShowsGore, answer(1));
            set(MissionLevel::kVolume, code({0xd9, 0x05, uint8_t(at), uint8_t(at >> 8), uint8_t(at >> 16), uint8_t(at >> 24), 0xc3}));
            set(MissionLevel::kScrollSpeed, answer(9));
            set(MissionLevel::kGameSpeed, answer(60));
            return guest::to_guest(own + 1);
        }();
        level->table = table;
        level->graphics.value = guest::to_guest(construct_graphic_list(kProgram, room<XIIIGraphicList>()));
        sounds = guest::ptr<SoundController>(guest::to_guest(sound_list::construct(room<SoundController>())));
        sounds->table = port::place("hooligans", tables::kSounds);
        sounds->ear_x = 400;
        sounds->ear_y = 300;
        level->sounds.value = guest::to_guest(sounds);
        engine->append(level);
        engine->level.value = guest::to_guest(level);
        level->animating = true;
        guest::ref<addr>(0x5460a8) = guest::to_guest(level);
        guest::ref<addr>(0x5460cc) = guest::to_guest(sounds);

        files = guest::ptr<MissionFiles>(guest::to_guest(construct_level(kProgram, room<MissionFiles>())));
        guest::ref<addr>(0x5460ac) = guest::to_guest(files);
        files->graphics = level->graphics;
        files->sounds = level->sounds;
        files->player = 1;
        files->player_count = 3;
        for (int i = 0; i < 3; ++i) files->start_x[i] = 10 * i, files->start_y[i] = 7 * i;
        auto* const map = construct_xiii_object(kProgram, room<TileMap>()), *const tiles = map;
        (void)tiles;
        auto* const m = guest::ptr<TileMap>(guest::to_guest(map));
        m->width = kWidth;
        m->height = kHeight;
        m->tiles.value = guest::alloc(kWidth * kHeight * 2);
        for (int i = 0; i < kWidth * kHeight; ++i) m->tiles.get()[i] = uint16_t(pick(0, 5));
        files->map.value = guest::to_guest(m);
        auto* const set = guest::ptr<TileSet>(guest::to_guest(construct_objects(kProgram, room<TileSet>(), true)));
        set->table = port::place("hooligans", tables::kTileSet);
        set->array.reserve(6, 4);
        for (int i = 0; i < 6; ++i) {
            auto* const t = run<Tile*>("HGTile::create");
            t->graphic.value = guest::to_guest(canvas(40, 40));
            set->items()[i].value = guest::to_guest(t);
        }
        files->tiles.value = guest::to_guest(set);
        auto* const stains = guest::ptr<GoreResourceSet>(guest::to_guest(construct_objects(kProgram, room<GoreResourceSet>(), true)));
        stains->table = port::place("hooligans", tables::kGoreResources);
        stains->sorts = 2;
        stains->array.reserve(20, 4);
        for (int i = 0; i < 20; ++i) {
            auto* const g = room<GoreResource>();
            construct_xiii_object(kProgram, g);
            g->graphic.value = guest::to_guest(canvas(4 + 3 * (i % 10), 3 + 2 * (i % 10)));
            stains->items()[i].value = guest::to_guest(g);
        }
        files->gore.value = guest::ref<addr>(0x546590) = guest::to_guest(stains);
        auto* const cells = room<logic::KnowledgeMap>();
        cells->width = kWidth * 2;
        cells->height = kHeight * 4;
        cells->cells.value = guest::alloc(uint32_t(cells->width * cells->height * 4));
        for (int i = 0; i < cells->width * cells->height; ++i) cells->cells.get()[i] = pick(0, 30) ? 0 : uint32_t(pick(0, 255)) << 16;
        files->cells.value = guest::to_guest(cells);

        guest::ref<Point>(0x5460b0) = {0, 0};
        guest::ref<Point>(0x5460a0) = {400, 300};
        const auto layer = [&]<class T>(addr at, T* l) {
            level->append(l);
            guest::ref<addr>(at) = guest::to_guest(l);
            return l;
        };
        auto* const ground = layer(0x5460bc, guest::ptr<TileLayer>(guest::to_guest(run<Layer*>("HGLayer::HGLayer", static_cast<Layer*>(room<TileLayer>()), 0, 0, 400, 300))));
        ground->table = port::place("hooligans", tables::kTileLayer);
        layer(0x5460c0, layers::construct_things(room<ThingLayer>(), 0, 0, 400, 300));
        layer(0x5460c4, run<Layer*>("HGLayer::HGLayer", room<Layer>(), 0, 0, 400, 300))->table = port::place("hooligans", tables::kProjectileLayer);
        run("HGTileLayer::on_populate", ground);
        run("HGLayer::on_populate", static_cast<Layer*>(thing_layer().get()));
        run("HGLayer::on_populate", projectile_layer().get());
        for (Layer* const l : {static_cast<Layer*>(ground), static_cast<Layer*>(thing_layer().get()), projectile_layer().get()}) run("HGLayer::set_size_in_tiles", l, kWidth, kHeight);
        run("HGTileLayer::set_map", ground, m);
        level->gore.value = guest::to_guest(run<SpaceNode*>("HGGoreMap::create"));
        run("HGGoreMap::set_size", level->gore.get(), kWidth * 40, kHeight * 40);
        run<Array*>("tCollection::tCollection", room<Array>(), true);

        auto* const v = guest::ptr<View>(guest::to_guest(space::construct_node(room<View>(), tables::kView)));
        v->size = {kWidth * 40, kHeight * 40};
        guest::ref<int32_t>(0x5320b8) = 160;
        auto* const p = guest::ptr<ViewPort>(guest::to_guest(space::construct_object(room<ViewPort>(), tables::kViewPort)));
        base::construct_list(kProgram, &p->things);
        p->things.table = port::place("hooligans", tables::kViewPortList);
        v->port.value = guest::to_guest(p);
        guest::ref<addr>(0x5460e0) = guest::to_guest(v);
        guest::ref<addr>(0x546238) = guest::to_guest(p);
        p->size = {400, 300};
        p->insert_below(v);
        run("HGView::show_window", v, 100, 60, 400, 300);

        auto* const resources = run<ResourceSet*>("HGResourceSet::create");
        resources->things.value = guest::to_guest(run<ResourceList*>("HGResourceList::create"));
        resources->things->set.value = guest::to_guest(resources);
        const auto list = [](const char* class_table, addr table) {
            (void)class_table;
            auto* const l = guest::ptr<FileResources>(guest::to_guest(construct_sorted_list(kProgram, room<FileResources>())));
            l->table = port::place("hooligans", table);
            return guest::to_guest(l);
        };
        resources->graphics.value = list("graphics", 0x4efca4);
        resources->sounds.value = list("sounds", 0x4efb64);
        guest::ref<addr>(0x5460d8) = guest::to_guest(resources);
        auto* const cache = guest::ptr<SequenceCache>(guest::to_guest(construct_xiii_list(kProgram, room<SequenceCache>())));
        cache->table = port::place("hooligans", tables::kSequenceCache);
        cache->graphics.value = guest::to_guest(construct_graphic_list(kProgram, room<XIIIGraphicList>()));
        guest::ref<addr>(0x546608) = guest::to_guest(cache);
        guest::ref<addr>(0x5460dc) = guest::to_guest(crowds());
        auto* const chants = guest::ptr<Chants>(guest::to_guest(sprite::construct(room<Chants>())));
        chants->table = port::place("hooligans", tables::kChants);
        guest::ref<addr>(0x5460d4) = guest::to_guest(chants);
    }
    ~World() { guest::ref<addr>(0x546b18) = guest::ref<addr>(0x545210) = 0; }

    XIIISprite* crowds() const {
        auto* const s = sprite::construct(room<XIIISprite>());
        s->table = port::place("hooligans", tables::kCrowds);
        return s;
    }
    static Sequence* sequence(int frames) {
        auto* const q = make<Sequence, sequence::construct>();
        for (int i = 0; i < frames; ++i) {
            auto* const f = make<Frame, frame::construct>();
            f->duration = uint32_t(pick(1, 3));
            f->left = pick(-20, 0);
            f->top = pick(-20, 0);
            f->data = guest::to_guest(canvas(pick(8, 40), pick(8, 30)));
            q->append(f);
        }
        return q;
    }
    ThingResource* resource(const char* name, int32_t kind, int32_t color_mode, bool parts) const {
        auto* const r = guest::ptr<ThingResource>(guest::to_guest(construct_objects(kProgram, room<ThingResource>(), true)));
        r->table = port::place("hooligans", kThingResource);
        set_text(&r->name, name);
        r->min_x = r->min_y = -20;
        r->max_x = r->max_y = 30;
        r->kind = kind;
        r->color_mode = color_mode;
        r->parts = parts;
        r->array.reserve(28, 4);
        for (int i = 0; i < 28; ++i) if (!i || pick(0, 3)) r->items()[i].value = guest::to_guest(move(i));
        auto* const node = run<ResourceNode*>("HGResourceNode::create");
        set_text(&node->name, name);
        node->data = guest::to_guest(r);
        node->own = pick(0, 1);
        resources::of_mission()->things->append(node);
        return r;
    }
    static constexpr addr kThingResource = 0x4f2644;
    static ResourceMove* move(int32_t number) {
        auto* const m = run<ResourceMove*>("HGResourceMove::create");
        m->number = int16_t(number);
        run("HGResourceMove::set_colors", m, 8);
        m->moves = flip();
        for (int32_t row = 0; row < 8; ++row) run<Sequence*>("HGResourceMove::store", m, row, 0, sequence(pick(1, 2)));
        return m;
    }
    enum Kind { kUnit, kLeader, kObject, kContainer, kPub, kVehicle, kBuilding, kKinds };
    static logic::ThingInfo* info(Kind kind, int32_t number) {
        static const addr vehicle = table_of(".?AVVehicleInfo@@");
        const int32_t x = pick(1, kWidth * 2 - 2), y = pick(1, kHeight * 4 - 2);
        logic::ThingInfo* i;
        switch (kind) {
        case kUnit: i = logic::construct(room<logic::UnitInfo>(), x, y, 0, 0, 0); break;
        case kLeader: i = logic::make_leader_info(); break;
        case kObject: i = logic::construct(room<logic::ThingInfo>(), x, y, 0, 0, 0); break;
        case kContainer: i = logic::construct(guest::ptr<logic::ContainerInfo>(guest::alloc(0x80))); break;
        case kPub: i = logic::construct(guest::ptr<logic::PubInfo>(guest::alloc(0x80))); break;
        case kBuilding: i = logic::construct(guest::ptr<logic::BuildingInfo>(guest::alloc(0x80))); break;
        default:
            i = logic::construct(guest::ptr<logic::ContainerInfo>(guest::alloc(0x80)));
            i->table = vehicle;
            static_cast<VehicleInfo*>(i)->driver = pick(-1, 5);
        }
        i->x = x;
        i->y = y;
        i->z = pick(0, 9) ? 0 : 1;
        i->direction = uint8_t(pick(0, 7));
        i->number = number;
        i->owner = pick(0, 2);
        i->status = flip() ? 0 : 1u << pick(0, 26);
        i->health = pick(0, 6) ? 0.75f : share();
        i->picture = pick(0, 12);                 // the others are cars, whose moves need the whole simulation
        i->step = 0;
        i->building_kind = pick(0, 15);
        using enum logic::Table;
        auto* const move = room<logic::Move>();
        move->table = logic::table(std::array{MoveRest, MoveWalk, MoveRun, MoveTurnRight, MoveThrow}[size_t(pick(0, 4))]);
        move->number = pick(0, 27);
        move->cells = int8_t(pick(0, 1));
        move->turn = int8_t(pick(-1, 1));
        for (uint8_t& d : move->durations) d = uint8_t(pick(0, 6));
        i->action.value = guest::to_guest(move);
        if (kind == kUnit || kind == kLeader) {
            auto* const u = static_cast<logic::UnitInfo*>(i);
            for (float* const f : {&u->consciousness, &u->fear, &u->anger, &u->beer, &u->dope, &u->stamina}) *f = share();
            u->weapon = pick(0, 6);
            u->ammo = pick(0, 2);
            u->leader = number + pick(1, 3);      // men who lead each other would be asked for ever
        }
        if (kind == kLeader) static_cast<logic::LeaderInfo*>(i)->group_id = uint8_t(pick(0, 5));
        if (kind == kPub || kind == kBuilding) static_cast<logic::BuildingInfo*>(i)->money = pick(0, 2);
        if (kind == kVehicle) {
            auto* const g = logic::construct(room<logic::GroundMap>());
            for (int d = 0; d < 8; ++d) for (int32_t gx = -1; gx <= 1; ++gx) for (int32_t gy = -2; gy <= pick(0, 2); ++gy) g->add(d, gx, gy);
            i->ground.value = guest::to_guest(g);
        }
        return i;
    }
    play::Thing* add(Kind kind, ThingResource* r) {
        auto* const t = run<play::Thing*>("HGThing::HGThing", room<play::Thing>(), info(kind, int32_t(things.size())), r);
        t->action = pick(0, 27);
        things.push_back(t);
        run("HGHooliganzLevel::add_thing", level, t);
        return t;
    }
    void fill(int n) {
        ThingResource* const people = resource("man", 1, 1, false);
        ThingResource* const cars = resource("car", 2, 2, true);
        ThingResource* const houses = resource("house", 3, 4, false);
        ThingResource* const other = resource("man in a suit", 0, 0, false);
        for (int i = 0; i < n; ++i) {
            const Kind kind = Kind(pick(0, kKinds - 1));
            add(kind, kind == kUnit || kind == kLeader ? people : kind == kVehicle ? cars : kind == kPub || kind == kBuilding ? houses : flip() ? other : nullptr);
        }
    }
};
XIIIMemoryStream* make_stream(uint32_t size) {
    XIIIMemoryStream* const stream = construct_memory_stream(room<XIIIMemoryStream>());
    stream->owns = true;
    stream->size = size;
    static_cast<XIIIStream*>(stream)->open(8, 0);
    return stream;
}

class Play : public testing::Test {
protected:
    static void SetUpTestSuite() {
        const char* const dir = std::getenv("HGN_GAME_DIR");
        if (!dir || !*dir) return;
        guest::use_machine_code();
        guest::install_signal_handlers();
        win32::Options options;
        options.game_dir = dir;
        net::provide_exports(&hgn::platform::post_task);
        win32::install(options, g_host);
        std::vector<guest::Module> modules;
        for (const char* const name : {"XIIIGame.dll", "Logix.dll", "Hooligans.exe"}) {
            std::string error;
            const auto m = guest::load_module(std::filesystem::path(dir) / name, std::string_view(name).ends_with("dll"), error);
            ASSERT_TRUE(m) << error;
            modules.push_back(*m);
        }
        for (const auto table : {base::bindings(), ui::bindings(), logic::bindings(), match::bindings()}) port::install(table, port::Mode::Native);
        port::install(play::bindings(), port::Mode::Check);
        std::set<addr> registrations;
        for (const port::Binding& b : base::bindings()) if (std::string_view(b.name).starts_with("register_") && b.module == std::string_view("hooligans")) registrations.insert(b.at);
        on_guest([&] {
            for (int i = 0; i < 2; ++i) guest::call(modules[size_t(i)].entry, {modules[size_t(i)].base, 1, 1});
            guest::call(guest::ref<addr>(0x5413d4), {}); // numbers in texts
            for (addr at = 0x528004; at < 0x52894c; at += 4) if (const addr f = guest::ref<addr>(at); registrations.contains(f)) guest::call(f, {});
            port::Original<void(addr)>{"xiiigame", 0x1000cf40, port::Convention::Cdecl}(0x535830); // the window and screen of the library
            auto* const settings = guest::ptr<addr>(guest::alloc(28));
            const addr title = guest::ref<addr>(0x52a014);
            const addr values[] = {modules[2].base, guest::to_guest(chars("")), 1, title, title, guest::ref<addr>(0x52a018), guest::ref<addr>(0x545214)};
            std::ranges::copy(values, settings);
            EXPECT_EQ((port::Original<int32_t(addr*, addr)>{"xiiigame", 0x1000cd60, port::Convention::Cdecl}(settings, 0)), 0);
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
constexpr uint32_t kSeeds = 6;

SpaceObject* object(SpaceObject* o) {
    space::construct_object(o, tables::kSpaceObject);
    o->place = {pick(-20, 1200), pick(-20, 1000)};
    o->size = {pick(0, 200), pick(0, 200)};
    return o;
}
SpaceNode* tree() {
    auto* const n = space::construct_node(room<SpaceNode>(), tables::kSpaceNode);
    n->size = {1200, 1000};
    guest::ref<int32_t>(0x5320b8) = 160;
    return n;
}
template <class F> void for_each_node(SpaceNode* n, F f) {
    if (!n) return;
    f(n);
    for (int i = 0; i < 2; ++i) for_each_node(n->halves[i].get(), f);
}

TEST_F(Play, SpaceTree) {
    play([] {
        for (uint32_t seed = 0; seed < kSeeds; ++seed) {
            const World world(seed);
            SpaceNode* const root = tree();
            std::vector<SpaceObject*> all;
            for (int i = 0; i < 25; ++i) {
                all.push_back(object(room<SpaceObject>()));
                run("XIIIBSPObject::insert_below", all.back(), root);
            }
            for (int i = 0; i < 40; ++i) {
                SpaceObject* const o = all[size_t(pick(0, 24))];
                SpaceNode* const old = o->node.get();
                run("XIIIBSPObject::unlink", o);
                o->place = {o->place.x + pick(-60, 60), o->place.y + pick(-60, 60)};
                if (flip()) run("XIIIBSPObject::insert_from", o, old);
                else run("XIIIBSPObject::link", o, old);
                run<bool>("XIIIBSPBounds::touches", o, all[0]);
                run<bool>("XIIIBSPBounds::lies_in", o, root);
            }
            play::Thing* const seer = room<play::Thing>();
            object(seer);
            for (const char* const visit : {"announce", "show_to", "copy_to"}) {
                CleanPatch* const patch = run<CleanPatch*>("HGCleanPatch::HGCleanPatch", room<CleanPatch>(), 3, 3, 4, 4, 0, 0);
                run<uint8_t>(std::string("XIIIBSPNode::") + visit, root, visit[0] == 's' ? static_cast<SpaceObject*>(view()->port.get()) : patch);
            }
            SpaceNode* const alone = tree();
            alone->size = {pick(100, 500), pick(100, 500)};
            run<SpaceNode*>("XIIIBSPNode::create_low", alone);
            run<SpaceNode*>("XIIIBSPNode::create_high", alone);
            run<Color*>("XIIIBSPNode::get_color", alone, room<Color>());
            run<Color*>("XIIIBSPBounds::get_color", alone, room<Color>());
        }
    });
}
TEST_F(Play, DrawingTheTree) {
    play([] {
        const World world(1);
        SpaceNode* const root = tree();
        for (int i = 0; i < 12; ++i) object(room<SpaceObject>())->insert_below(root);
        XIIIGraphicNode* const map = canvas(120, 100);
        map->create_lock();
        auto* const part = space::construct_bounds(room<SpaceBounds>(), {200, 100}, {500, 700}, tables::kSpaceBounds);
        for (const float scale : {0.1f, 0.05f, 0.2f})
            for (const auto& [x, y] : {std::pair{0, 1}, {1, 0}}) {
                run<bool>("XIIIBSPNode::draw", root, map, scale, x, y);
                run<bool>("XIIIBSPNode::draw_part", root, map, part, scale, x, y);
                for (SpaceObject* o = root->first.get(); o; o = o->next.get()) {
                    run<bool>("XIIIBSPBounds::draw", o, map, scale, x, y);
                    run<bool>("XIIIBSPBounds::draw_part", o, map, part, scale, x, y);
                }
                hgn::play::platform::select_pixel_at(map->canvas, 5, 5);
                run("next_line", map, 30, 20);
            }
        map->release_lock();
    });
}
TEST_F(Play, TreesInFiles) {
    play([] {
        for (uint32_t seed = 0; seed < kSeeds; ++seed) {
            const World world(seed);
            XIIIMemoryStream* const stream = make_stream(1 << 18);
            SpaceNode* const map = run<SpaceNode*>("HGGoreMap::create");
            run("HGGoreMap::set_size", map, 1200, 1000);
            for (int i = 0; i < 12; ++i) {
                Gore* const g = run<Gore*>("HGGore::create");
                g->place = {pick(0, 1100), pick(0, 900)};
                g->size = {pick(1, 60), pick(1, 40)};
                run("HGGore::set_sort", g, pick(1, 2));
                run<float>("HGGore::set_part", g, share());
                g->insert_below(map);
            }
            const auto both = [&](const std::string& save, const std::string& load, auto* from, auto* to) {
                stream->position = 0;
                run<bool>(save, from, stream);
                stream->position = 0;
                run<bool>(load, to, stream);
            };
            SpaceNode* const copy = run<SpaceNode*>("HGGoreMap::create");
            both("XIIIBSPBounds::save_place", "XIIIBSPBounds::load_place", map, copy);
            both("XIIIBSPBounds::save_size", "XIIIBSPBounds::load_size", map, copy);
            both("XIIIBSPNode::save_objects", "XIIIBSPNode::load_objects", map, copy);
            both("XIIIBSPNode::save_low", "XIIIBSPNode::load_low", map, copy);
            both("XIIIBSPNode::save_high", "XIIIBSPNode::load_high", map, copy);
            stream->position = stream->size;
            for (const char* const name : {"load_objects", "save_objects", "load_low", "save_low", "load_high", "save_high"}) run<bool>(std::string("XIIIBSPNode::") + name, copy, stream);
            run("XIIIBSPNode::on_free", copy);
            Gore* const stain = run<Gore*>("HGGore::HGGore", room<Gore>(), 5, 300, 200, 1, 0.25f);
            for (const float more : {0.01f, 0.2f, 0.4f, 0.9f}) run<bool>("HGGore::grow", stain, more);
            run<bool>("HGGore::on_load_from", stain, static_cast<XIIIObject*>(nullptr));
            run<SpaceNode*>("HGGoreMapNode::create");
            for (int i = 0; i < 15; ++i) run("HGHooliganzLevel::add_gore", world.level, pick(-2, 60), pick(-2, 101), pick(1, 2), share());
        }
    });
}
TEST_F(Play, Tiles) {
    play([] {
        for (uint32_t seed = 0; seed < kSeeds; ++seed) {
            const World world(seed);
            TileLayer* const ground = tile_layer().get();
            for (int i = 0; i < 30; ++i) run<bool>("HGTileLayer::scroll_by", ground, pick(-90, 100), pick(-90, 100));
            for (int i = 0; i < 6; ++i) run<bool>("HGTileLayer::scroll_to", ground, pick(0, 800), pick(0, 700));
            for (int i = 0; i < 4; ++i) run("HGTileGraphic::on_select_frame", ground->graphic.get());
            run("HGTileGraphic::draw_water", ground->graphic.get());
            run("HGTileGraphic::draw", ground->graphic.get());
            for (Layer* const l : {static_cast<Layer*>(thing_layer().get()), projectile_layer().get()})
                for (int i = 0; i < 10; ++i) run<bool>("HGLayer::scroll_by", l, pick(-90, 100), pick(-90, 100));
            for (int i = 0; i < 8; ++i) run<CleanPatch*>("HGTileGraphic::create_patch", ground->graphic.get(), pick(-3, 30), pick(-3, 25), pick(-1, 6), pick(-1, 6), 0, 0);
            Input* const input = room<Input>();
            for (int i = 0; i < 12; ++i) {
                *input = {{}, uint32_t(pick(0, 3)), uint32_t(pick(0, 63)), pick(-5, 405), pick(-5, 305), 0};
                for (const char* const event : {"mouse_down", "mouse_click", "mouse_double_click"}) run<bool>(std::string("HGTileGraphic::on_") + event, ground->graphic.get(), input);
            }
            run<XIIIGraphicNode*>("HGHooliganzLevel::draw_screen", world.level);
            run<TileSet*>("HGTileSet::create");
            run<bool>("XIIIAnimator::is_animating", static_cast<XIIIAnimator*>(world.level));
            for (int i = -1; i < 6; ++i) run<XIIIGraphicNode*>("HGTileSet::graphic", world.files->tiles.get(), i);
        }
    });
}
TEST_F(Play, Things) {
    play([] {
        for (uint32_t seed = 0; seed < kSeeds; ++seed) {
            World world(seed);
            world.fill(24);
            const auto any = [&] { return world.things[size_t(pick(0, int32_t(world.things.size()) - 1))]; };
            for (play::Thing* const t : world.things) {
                if (t->info->is_unit() && pick(0, 3) == 0) t->container.value = guest::to_guest(any());
                for (int32_t command = -1; command <= 25 && t->resource; ++command) { // the original does not look whether there are pictures
                    run<bool>("HGThing::can_do", t, command);
                    run<bool>("HGThing::can_be_target", t, command);
                }
                run<int32_t>("HGThing::usual_command", t);
                run<uint32_t>("HGThing::group_of", t);
                run<bool>("HGThing::is_hard_core", t);
                run<bool>("HGThing::has_guests", t);
                run<int32_t>("HGThing::building_kind", t);
                run<uint32_t>("HGThing::color", t);
                run<const char*>("HGThing::resource_name", t);
                run<play::Thing*>("HGThing::driver", t);
                run("HGHooliganzLevel::look_at_thing", world.level, t);
            }
            for (int i = 0; i < 40; ++i) {
                play::Thing *const t = any(), *const other = any();
                if (flip()) run("HGThing::add_content", t, other);
                else run("HGThing::remove_content", t, other);
                run<bool>("HGThing::has_guests", t);
            }
            for (int i = 0; i < 10; ++i) run<play::Thing*>("HGHooliganzLevel::find_thing", world.level, pick(0, 40));
            XIIIGraphicNode* const map = canvas(120, 100);
            map->create_lock();
            for (play::Thing* const t : world.things) run<bool>("HGThing::draw", t, map, 0.1f, 0, 1);
            map->release_lock();
            ThingResource* const bench = world.resource("bench", 0, 0, false);
            for (int i = 0; i < 6; ++i) {
                play::Thing* const t = run<play::Thing*>("HGThing::HGThing", room<play::Thing>(), World::info(World::kObject, 90), bench);
                if (flip()) run("HGView::insert", view().get(), t);
                else run("HGView::insert_object", view().get(), static_cast<SpaceObject*>(t));
            }
            for (int i = 0; i < 12; ++i) run("HGView::scroll_by", view().get(), pick(-200, 200), pick(-200, 200));
            for (int i = 0; i < 4; ++i) run("HGView::scroll_to", view().get(), pick(-10, 900), pick(-10, 800));
            run("HGView::middle", view().get(), room<int32_t>(), room<int32_t>());
            run("HGHooliganzLevel::set_money", world.level, 55);
            for (int i = 0; i < 8; ++i) {
                run("HGHooliganzLevel::start_scroll", world.level, i);
                run("HGHooliganzLevel::stop_scroll", world.level, pick(0, 7));
            }
        }
    });
}
TEST_F(Play, ThingLayer) {
    play([] {
        for (uint32_t seed = 0; seed < kSeeds; ++seed) {
            World world(seed);
            world.fill(30);
            ThingLayer* const l = thing_layer().get();
            std::vector<XIIISprite*> marks;
            for (int i = 0; i < 6; ++i) {
                XIIISprite* const s = sprite::construct(room<XIIISprite>());
                s->left = pick(0, 1200);
                s->top = pick(0, 1000);
                marks.push_back(s);
                run("HGThingLayer::add_sprite", l, s);
            }
            auto* const effect = guest::ptr<base::List>(guest::to_guest(base::construct_data_list(kProgram, room<base::List>())));
            for (int i = 0; i < 5; ++i) {
                auto* const p = guest::ptr<HGEffectParticle>(guest::to_guest(sprite::construct(room<HGEffectParticle>())));
                p->flags = p->flags | sprite_flag::kOwnDepth;
                p->ground_x = pick(0, 1200);
                p->ground_y = pick(0, 1000);
                auto* const node = base::construct_data_node(kProgram, room<base::DataNode>());
                node->data = guest::to_guest(p);
                effect->append(node);
            }
            run("HGThingLayer::add_effect", l, effect);
            for (int round = 0; round < 3; ++round) {
                for (play::Thing* const t : world.things) if (t->sprite && flip()) t->sprite->left = t->sprite->left + pick(-60, 60), t->sprite->top = t->sprite->top + pick(-60, 60);
                run("HGThingLayer::order_composites", l);
                run("HGThingLayer::on_select_frame", l);
                Ptr<XIIISprite>* const pair = guest::ptr<Ptr<XIIISprite>>(guest::alloc(8));
                const auto choose = [&](const SpriteArray& a) { pair[0].value = guest::to_guest(a[pick(0, a.count - 1)]), pair[1].value = guest::to_guest(a[pick(0, a.count - 1)]); };
                for (int i = 0; i < 40; ++i) {
                    choose(*l->sprites);
                    run<int32_t>("compare_sprites", pair, pair + 1);
                }
                for (int32_t c = 0; c < l->composites->count; ++c) {
                    choose((*l->composites)[c]->sprites);
                    run<int32_t>("compare_in_composite", pair, pair + 1);
                    pair[0].value = guest::to_guest((*l->composites)[c]);
                    for (int32_t k = 0; k < l->composites->count; ++k) {
                        pair[1].value = guest::to_guest((*l->composites)[k]);
                        run<int32_t>("compare_composites", pair, pair + 1);
                    }
                    run("HGSortComposite::measure", (*l->composites)[c]);
                }
                run<int32_t>("compare_addresses", pair, pair + 1);
                run<int32_t>("compare_things", pair, pair + 1);
                if (round == 1) run("HGThingLayer::switch_frames", l);
                if (l->shows_frames) run("HGThingLayer::show_frames", l);
            }
            run("HGThingLayer::switch_frames", l);
            for (XIIISprite* const s : marks) run("HGThingLayer::remove_sprite", l, s);
            run("HGThingLayer::remove_effect", l, effect);
            for (play::Thing* const t : world.things) if (t->sprite && flip()) run("HGThingLayer::remove_thing", l, t);
            Array* const a = run<Array*>("tCollection::tCollection_sized", room<Array>(), 5, 0);
            run<Array*>("HGSortComposites::HGSortComposites", room<Array>());
            auto* const element = room<addr>();
            for (int i = 0; i < 20; ++i) {
                *element = uint32_t(pick(1, 1000)) * 4;
                run<bool>("tCollection::find_place", a, element, room<int32_t>());
                run<Array*>("tCollection::insert_sorted", a, element);
                run("tCollection::insert", a, pick(0, a->count - 1), 1);
            }
            for (const char* const name : {"tCollection::~tCollection", "HGThings::~HGThings", "HGSortSprites::~HGSortSprites", "HGSortComposites::~HGSortComposites"}) run(name, a);
        }
    });
}
TEST_F(Play, Appearances) {
    play([] {
        for (uint32_t seed = 0; seed < kSeeds; ++seed) {
            World world(seed);
            world.fill(16);
            Input* const input = room<Input>();
            for (play::Thing* const t : world.things) {
                Appearance* const s = t->sprite.get();
                if (!s || !s->list) continue;
                for (int i = 0; i < 4; ++i) {
                    *input = {{}, uint32_t(pick(0, 3)), uint32_t(pick(0, 63)), pick(0, 400), pick(0, 300), 0};
                    for (const char* const event : {"enter", "move", "down", "click", "double_click", "leave"}) run<bool>(std::string("HGAppearance::on_mouse_") + event, s, input);
                    run<bool>("HGAppearance::is_transparent", s, s->actual_left + pick(-3, 30), s->actual_top + pick(-3, 30));
                    run("HGAppearance::place", s, pick(0, 1000), pick(0, 1000));
                    run("HGAppearance::begin_motion", s, pick(1, 12), float(pick(-20, 20)), float(pick(-20, 20)));
                    run("HGAppearance::on_move", s);
                    run("HGAppearance::select_picture", s, pick(0, 27), pick(0, 7), pick(0, 7));
                }
                run("HGAppearance::show_shadow", s, true);
                run("HGAppearance::show_shadow", s, false);
                run("HGAppearance::on_stop_motion", s);
                run("HGAppearance::move_sound", s, 4, 4);
                run("HGAppearance::stop_sound", s);
                run("HGThing::set_covered", t, flip());
                run("HGThing::set_covered", t, false);
                run("HGThing::move_to", t, pick(0, 1100), pick(0, 900), pick(0, 60), pick(0, 60));
                run("HGThing::set_container", t, flip() ? world.things[0] : nullptr);
                run("HGThing::set_container", t, nullptr);
            }
            for (base::Node* n = world.level->buildings->first.get(); n; n = n->next.get()) {
                Building* const b = guest::ptr<Building>(static_cast<base::DataNode*>(n)->data);
                for (play::Thing* const t : world.things) run<bool>("HGBuilding::see", b, t);
                XIIIGraphicNode* const map = canvas(120, 100);
                map->create_lock();
                run<bool>("HGBuilding::draw", b, map, 0.1f, 0, 1);
                map->release_lock();
                run<SpaceBounds*>("XIIIBSPBounds::XIIIBSPBounds", room<Building>());
                run<Building*>("HGBuilding::HGBuilding", room<Building>(), b->thing.get());
            }
        }
    });
}
TEST_F(Play, SceneryWithoutPicture) {             // our own repair, not in the original
    play([] {
        World world(1);
        ThingResource* const r = world.resource("bench", 0, 0, false);
        r->items()[14].value = 0;
        r->items()[15].value = guest::to_guest(World::move(15));
        play::Thing* const t = world.add(World::kObject, r);
        const auto shown = [&](int32_t action, bool repairs, addr before) {
            t->sprite->sequence.value = before;
            appearance::repairs_scenery = repairs;
            appearance::select_picture(t->sprite.get(), action, 2, 0);
            appearance::repairs_scenery = false;
            return t->sprite->sequence.value;
        };
        const addr rest = r->animation(0, 2, 0), other = r->animation(15, 2, 0);
        EXPECT_NE(rest, 0u);
        EXPECT_EQ(shown(14, true, 0), rest);
        EXPECT_EQ(shown(14, false, 0), 0u);
        EXPECT_EQ(shown(14, true, other), other);  // the old picture stays
        EXPECT_EQ(shown(15, true, 0), other);
    });
}
TEST_F(Play, Resources) {
    play([] {
        for (uint32_t seed = 0; seed < kSeeds; ++seed) {
            World world(seed);
            world.resource("man", 1, 1, false);
            world.resource("man in a suit", 1, 2, true);
            world.resource("car", 2, 2, true);
            ResourceSet* const set = resources::of_mission();
            for (const char* const name : {"man in a suit", "man", "car", "nothing", "man in a suit"}) {
                auto* const r = run<ThingResource*>("HGResourceSet::use", set, chars(name));
                if (!r) continue;
                run("HGResourceSet::stop_using", set, r);
                run<ThingResource*>("HGResourceSet::use", set, chars(name));
            }
            auto* const node = static_cast<ResourceNode*>(set->things->first.get());
            run<bool>("HGResourceNode::add_user", node);
            run<bool>("HGResourceNode::remove_user", node);
            run("HGResourceNode::set_own", node, 3);
            run<bool>("HGResourceNode::add_user", node);
            run("HGResourceSet::stop_using_node", set, node);
            run<ResourceNode*>("HGResourceList::create_node", set->things.get());

            XIIIMemoryStream* const stream = make_stream(1 << 20);
            const auto rewind = [&] { stream->position = 0; };
            ResourceMove* const m = World::move(3);
            for (int32_t row = -1; row < 9; ++row)
                for (int32_t color = -1; color < 9; ++color) {
                    run<Sequence*>("HGResourceMove::sequence", m, row, color);
                    if (color < 1 || pick(0, 7) == 0) run<Sequence*>("HGResourceMove::find", m, row, color);
                }
            for (int32_t direction = 0; direction < 8; ++direction) run<Sequence*>("HGResourceMove::animation", m, direction, 0);
            run<Sequence*>("HGResourceMove::part", m, 2, 0);
            run<Sequence*>("HGResourceMove::store", m, 2, 0, World::sequence(2));
            run<Sequence*>("HGResourceMove::store", m, 9, 1, World::sequence(1));
            run("HGResourceMove::drop", m, 9, 1);
            run<Sequence*>("HGResourceMove::store", m, 3, 0, static_cast<Sequence*>(nullptr));
            m->sound.value = guest::to_guest(world.sounds->add_loaded(chars("Alarm")));
            for (const char* const what : {"sound", "masks"}) {
                rewind();
                run<bool>(std::string("HGResourceMove::save_") + what, m, stream);
                rewind();
                run<bool>(std::string("HGResourceMove::load_") + what, m, stream);
            }
            m->sound.value = 0;
            rewind();
            run<bool>("HGResourceMove::save_sound", m, stream);
            rewind();
            run<bool>("HGResourceMove::load_sound", m, stream);
            for (const auto& [name, value] : {std::pair{"number", 7}, {"sequences", 4}, {"colors", 5}, {"repeats", -2}, {"moves", 1}, {"bytes", 99}}) run(std::string("HGResourceMove::set_") + name, m, value);
            run<bool>("HGResourceMove::on_load_from", m, static_cast<XIIIObject*>(nullptr));
            run("HGResourceMove::do_deactivate", m);
            run("HGResourceMove::do_deactivate", World::move(4));
            rewind();
            set->sounds->size = 40;
            set->graphics->size = 50;
            run<bool>("HGResourceSet::save_bytes", set, stream);
            rewind();
            run<bool>("HGResourceSet::load_bytes", set, stream);
            rewind();
            run<bool>("HGResourceNode::save_data", node, stream);
            GoreResource* const picture = room<GoreResource>();
            construct_xiii_object(kProgram, picture);
            picture->graphic.value = guest::to_guest(canvas(6, 6));
            rewind();
            run<bool>("HGGoreResource::save_picture", picture, stream);
            rewind();
            run<bool>("HGGoreResource::load_picture", picture, stream);
        }
    });
}
TEST_F(Play, Sounds) {
    play([] {
        for (uint32_t seed = 0; seed < kSeeds; ++seed) {
            World world(seed);
            world.fill(20);
            Sound2D* const s = run<Sound2D*>("HG2DSoundController::create_node", static_cast<XIIIList*>(world.sounds));
            world.sounds->append(s);
            for (int i = 0; i < 6; ++i) {
                run("HG2DSoundNode::play_at", s, pick(0, 900), pick(0, 900), share(), static_cast<XIIINode*>(nullptr));
                run("HG2DSoundNode::move", s, pick(0, 900), pick(0, 900));
                run("HG2DSoundNode::change_volume", s, share());
                run("HG2DSoundNode::update_volume", s, 0.5f);
                run("HG2DSoundNode::update", s, pick(0, 900), pick(0, 900));
                run("HG2DSoundController::set_ear", world.sounds, pick(0, 900), pick(0, 900));
            }
            set_text(&s->name, "Alarm");
            run<XIIIMediaNode*>("HG2DSoundController::add_copy", world.sounds, static_cast<XIIIMediaNode*>(s));
            run("HG2DSoundController::check", world.sounds);
            std::vector<play::Thing*> fighters;
            for (play::Thing* const t : world.things) if (t->resource) fighters.push_back(t);
            FightCrowd* const crowd = run<FightCrowd*>("HGFightCrowd::HGFightCrowd", room<FightCrowd>());
            run("HGFightCrowd::join", crowd, fighters[0]);
            run("HGFightCrowd::move_sound", crowd);
            for (int step = 0; step < 4; ++step) {
                for (int i = 0; i < 10; ++i) run("HGSoundCrowdControl::add_fight", guest::ptr<XIIISprite>(guest::ref<addr>(0x5460dc)), fighters[size_t(pick(0, int32_t(fighters.size()) - 1))], pick(0, 27));
                run("HGSoundCrowdControl::on_select_frame", guest::ptr<XIIISprite>(guest::ref<addr>(0x5460dc)));
            }
            auto* const chants = guest::ptr<Chants>(guest::ref<addr>(0x5460d4));
            for (int i = 0; i < 25; ++i) {
                play::Thing* const t = world.things[size_t(pick(0, 19))];
                if (pick(0, 2)) run("HGChantController::begin", chants, t);
                else run("HGChantController::end", chants, t);
                if (i % 5 == 0) run("HGChantController::on_select_frame", chants);
                if (i % 9 == 0) run("HGChantController::on_stop_sound", chants, static_cast<XIIIMediaNode*>(nullptr));
            }
        }
    });
}
TEST_F(Play, Projectiles) {
    play([] {
        for (uint32_t seed = 0; seed < kSeeds; ++seed) {
            World world(seed);
            struct Pictures { Ptr<Sequence> of[9][15]; };
            struct Impacts { Ptr<XIIIMediaNode> of[9][4]; };
            Pictures* const pictures = room<Pictures>();
            for (int kind = 1; kind < 9; ++kind) if (kind != 3 && kind != 6) for (auto& p : pictures->of[kind]) p.value = guest::to_guest(World::sequence(3));
            guest::ref<addr>(0x5463b4) = guest::to_guest(pictures);
            guest::ref<addr>(0x5463b0) = guest::to_guest(room<Impacts>());
            guest::ref<addr>(0x5463b8) = guest::to_guest(World::sequence(1));
            for (int32_t kind = 0; kind < 9; ++kind)
                for (int i = 0; i < 4; ++i) {
                    const int32_t x = pick(0, 59), y = pick(0, 99);
                    if (i) run("HGHooliganzLevel::add_projectile", world.level, x, y, pick(0, 59), pick(0, 99), kind);
                    else run("HGHooliganzLevel::add_projectile", world.level, x, y, x, y, kind);
                    auto* const p = static_cast<Projectile*>(projectile_layer()->last.get());
                    if (flip()) run("HGProjectile::begin", p, pick(-1, 18), float(pick(-300, 300)), float(pick(-300, 300)));
                    for (int step = 0; step < 5; ++step) run("HGProjectile::on_move", p);
                    run("HGProjectile::on_stop_motion", p);
                    run("HGProjectileLayer::on_select_frame", projectile_layer().get());
                }
            auto* const manager = effect_manager::construct(room<HGEffectManager>(), thing_layer().get(), 24);
            manager->table = port::place("hooligans", tables::kEffects);
            world.level->effects.value = guest::to_guest(manager);
            for (int32_t i = 0; i < HGEffectManager::kPictures; ++i) // the archive with the pictures is not open here
                for (int n = 0; n < 3; ++n) {
                    auto* const f = make<Frame, frame::construct>();
                    f->duration = 2;
                    f->data = guest::to_guest(canvas(10 + n, 10));
                    manager->pictures.get()[i]->append(f);
                }
            for (const int32_t kind : {1, 3, 4, 5, 6, 8, 9, 2, 0, 10}) run("HGHooliganzLevel::add_effect", world.level, pick(0, 50), pick(0, 90), 1u, kind);
            run("HGEffects::on_finished", manager, guest::ptr<base::List>(static_cast<base::DataNode*>(manager->first.get())->data));
            effect_manager::destroy(manager);         // there can be only one
            world.level->effects.value = 0;

            world.fill(10);
            for (int i = 0; i < 8; ++i) guest::ref<addr>(0x5463c8 + addr(i) * 4) = i == 6 ? 0 : guest::to_guest(World::sequence(2));
            for (addr at = 0x5463e8; at <= 0x5463fc; at += 4) guest::ref<addr>(at) = guest::to_guest(World::sequence(2));
            for (play::Thing* const t : world.things) {
                Emoticon* const e = emoticon::construct(room<Emoticon>(), t);
                run("HGEmoticon::on_populate", e);
                for (int step = 0; step < 40; ++step) {
                    if (step == 20) t->info->status = pick(0, 1) ? 1u << 20 : 1u << pick(8, 11);
                    if (step == 25) t->info->status = 0, t->action = 18;
                    run("HGEmoticon::on_select_frame", e);
                    if (e->sequence && flip()) e->frame.value = e->sequence->last.value;
                }
            }
        }
    });
}
TEST_F(Play, SelectorAndFiles) {
    play([] {
        const World world(3);
        run("HGHooliganzLevel::create_selector", world.level, 400, 300);
        XIIISprite* const s = world.level->selector.get();
        Input* const input = room<Input>();
        for (const uint32_t key : {0x10u, 0x11u, 0x12u, 0x10u}) {
            input->key = key;
            run<bool>("HGSelector::on_key_down", s, input);
            run("HGSelector::on_select", s, 1, 2, pick(2, 5), pick(2, 5));
            if (key != 0x12) run<bool>("HGSelector::on_key_up", s, input);
        }
        MissionFiles* const f = world.files;
        run<int32_t>("HGLevel::width", f);
        run<int32_t>("HGLevel::height", f);
        for (int i = 0; i < 60; ++i) run<bool>("HGLevel::is_free", f, pick(-2, 70), pick(-2, 110));
        for (int i = -1; i < 5; ++i) run("HGLevel::start_place", f, i, room<int32_t>(), room<int32_t>());
        f->mastermind_size = 0;
        run("HGLevel::load_opponents", f, 0u, 0u);
        run("HGLevel::load_opponents", f, guest::alloc(8), 8u); // nothing that can be read: new ones are made. The original cannot destroy such a mastermind
        f->mastermind.value = 0;
        run<XIIISortedList*>("HGLevel::create_sound_source", f);
        run<XIIIGraphicList*>("HGHooliganzLevel::create_graphic_source", world.level);
        run<XIIISortedList*>("HGHooliganzLevel::create_sound_source", world.level);
        run("HGDesktop::on_populate", [] { XIIICell* const c = construct_cell(kProgram, room<XIIICell>()); c->width = 800; c->height = 600; return c; }());
        for (int i = 0; i < 10; ++i) run("HGHooliganzLevel::look_at", world.level, pick(-10, 1300), pick(-10, 1100));
        run("HGLevel::on_free", f);
    });
}
TEST_F(Play, MissingAndTruncatedSaveParts) {
    const auto root = std::filesystem::temp_directory_path() / ("hgn-play-" + std::to_string(::getpid()));
    std::filesystem::create_directories(root / "save");
    const auto put = [&](const char* name, uint32_t logic_size) {
        struct Entry { char part[56]; uint32_t at, size; };
        struct { char mark[4]; uint32_t directory, bytes; char logic[8], mind[4], bots[4]; Entry entries[3]; } file{
            {'P', 'A', 'C', 'K'}, 28, 192, "content", "AI", "bot", {{"BotList", 24, 4}, {"logix", 12, logic_size}, {"MasterMind", 20, 5000}}};
        if (!logic_size) std::strcpy(file.entries[1].part, "extra");
        std::ofstream(root / "save" / name, std::ios::binary).write(reinterpret_cast<const char*>(&file), sizeof file);
    };
    put("missing.x13", 0);
    put("cut.x13", 5000);
    put("level.x13", 8);
    hgn::platform::set_folders({root, root});
    play([] {
        const port::Original<addr(const char*, bool)> open{"xiiigame", 0x1001a5e0, port::Convention::Cdecl};
        const port::Original<bool(addr)> close{"xiiigame", 0x1001aa00, port::Convention::Cdecl};
        const World world(5);
        auto* const g = game::construct(room<Game>());
        auto& menu_slot = variable<XIIILevel>(0x545fb4);
        const addr previous_menu = std::exchange(menu_slot.value, guest::to_guest(room<screens::HGMenuLevel>()));
        std::strcpy(g->level_name, "Level1");
        world.files->title.value = guest::to_guest(chars(g->level_name));
        const char* const level = chars("C:\\Hooligans\\save\\level.x13");
        const addr archive = open(level, false);
        ASSERT_NE(archive, 0u);
        ASSERT_TRUE(game::read_part(chars("logix"), archive, &g->logic_data, &g->logic_size));
        close(archive);
        const addr previous = g->logic_data;
        ASSERT_NE(previous, 0u);
        EXPECT_EQ(g->logic_size, 8u);
        EXPECT_STREQ(guest::ptr<char>(previous), "content");

        g->look_x = 123;
        EXPECT_FALSE(game::load(g, chars("C:\\Hooligans\\save\\missing.x13")));
        EXPECT_EQ(g->logic_data, previous);
        EXPECT_EQ(g->logic_size, 8u);
        EXPECT_FALSE(guest::is_released(previous));
        EXPECT_FALSE(game::load(g, chars("C:\\Hooligans\\save\\cut.x13")));
        EXPECT_TRUE(guest::is_released(previous));
        ASSERT_NE(g->logic_data, 0u);
        EXPECT_EQ(g->logic_size, 5000u);
        EXPECT_STREQ(guest::ptr<char>(g->logic_data), "content");
        EXPECT_EQ(g->look_x, 123);
        EXPECT_EQ(the_mission(), world.level);

        ASSERT_TRUE(game::load(g, level));        // truncated MasterMind, but a complete BotList
        EXPECT_EQ(g->logic_size, 8u);
        EXPECT_EQ(g->mastermind_data, 0u);
        EXPECT_EQ(g->mastermind_size, 0u);
        ASSERT_NE(g->bots_data, 0u);
        EXPECT_EQ(g->bots_size, 4u);
        EXPECT_STREQ(guest::ptr<char>(g->bots_data), "bot");
        EXPECT_TRUE(g->has_restarted);
        menu_slot.value = previous_menu;
    });
    const auto& options = hgn::platform::host_options();
    hgn::platform::set_folders({options.game_dir, options.overlay_dir});
    std::filesystem::remove_all(root);
}
// Functions that make pictures or send texts: a comparison in the program ends there and goes on with the original, so run() gives the
// result of the original, and the test compares it with ours.
std::vector<uint32_t> pixels(XIIIGraphicNode* g) {
    std::vector<uint32_t> all;
    if (!g) return all;
    const bool was_locked = bool(g->canvas);
    const addr at = was_locked ? addr(g->canvas) : g->create_lock();
    for (int32_t y = 0; y < g->height; ++y) for (int32_t x = 0; x < g->width; ++x) all.push_back(base::platform::get_pixel_color_at(at, x, y));
    if (!was_locked) g->release_lock();
    return all;
}
XIIIGraphicNode* badge(int32_t side) {
    XIIIGraphicNode* const g = canvas(side, side);
    const addr at = g->create_lock();
    for (int32_t y = 0; y < side; ++y)
        for (int32_t x = 0; x < side; ++x) base::platform::set_pixel_color_at(at, x, y, pick(0, 5) ? base::platform::get_color(x * 2, y * 2, pick(0, 255)) : base::platform::get_color(255, 0, 255));
    g->release_lock();
    return g;
}
struct Street {                                   // everything that a painted pub changes
    std::vector<uint16_t> map;
    std::vector<std::vector<uint32_t>> tiles;
    std::vector<std::array<int32_t, 5>> pubs;
    std::vector<uint32_t> screen;
    explicit Street(const World& w, const ShopFronts* s) {
        map.assign(w.files->map->tiles.get(), w.files->map->tiles.get() + World::kWidth * World::kHeight);
        for (int32_t i = 0; i < w.files->tiles->array.count; ++i) tiles.push_back(pixels(static_cast<Tile*>(w.files->tiles->items()[i].get())->graphic.get()));
        for (const XIIINode* n = s->first.get(); n; n = n->next.get()) {
            const auto& f = *static_cast<const ShopFront*>(n);
            pubs.push_back({f.x, f.y, f.player, f.direction, f.first_tile});
        }
        screen = pixels(tile_layer()->graphic->picture.get());
    }
    bool operator==(const Street&) const = default;
};
TEST_F(Play, PaintedPubs) {
    play([] {
        for (uint32_t seed = 0; seed < kSeeds; ++seed) {
            std::vector<Street> results[2];
            std::vector<std::vector<uint32_t>> signs[2];
            for (const bool ours : {false, true}) {
                const World world(seed);
                auto* const s = run<ShopFronts*>("HGPubMarkers::HGPubMarkers", room<ShopFronts>());
                guest::ref<addr>(0x5451f4) = guest::to_guest(s);
                for (int32_t player = 1; player < 6; ++player) run("HGPubMarkers::set_badge", s, player, player == 3 ? badge(60) /* no sign: add() would then keep what was in the memory */ : player == 5 ? nullptr : badge(98));
                if (ours) shop_fronts::make_signs(s);
                else run("HGPubMarkers::make_signs", s);
                for (int32_t i = 0; i < ShopFronts::kPlayers; ++i) for (const auto& g : {s->right[i], s->left[i]}) signs[ours].push_back(pixels(g.get()));
                std::vector<std::array<int32_t, 4>> pubs;
                for (int i = 0; i < 9; ++i) pubs.push_back({pick(6, 48), pick(3, 78), std::array{1, 2, 4, 5}[size_t(pick(0, 3))], std::array{1, 7, 7, 1, 3}[size_t(pick(0, 4))]});
                pubs.push_back(pubs[0]);          // is there already
                for (const auto& [x, y, player, direction] : pubs) {
                    if (ours) shop_fronts::add(s, x, y, player, direction);
                    else run("HGPubMarkers::add", s, x, y, player, direction);
                    results[ours].emplace_back(world, s);
                }
                for (int i = 0; i < 4; ++i) {
                    const auto& [x, y, player, direction] = pubs[size_t(pick(0, 8))];
                    if (ours) shop_fronts::remove(s, x, y, player);
                    else run("HGPubMarkers::remove", s, x, y, player);
                    results[ours].emplace_back(world, s);
                }
                if (ours) shop_fronts::clear(s);
                else run("HGPubMarkers::clear", s);
                results[ours].emplace_back(world, s);
            }
            EXPECT_TRUE(signs[0] == signs[1]) << "signs, seed " << seed;
            EXPECT_GT(std::ranges::count_if(signs[0], [](const auto& p) { return !p.empty(); }), 5);
            ASSERT_EQ(results[0].size(), results[1].size());
            for (size_t i = 0; i < results[0].size(); ++i) {
                EXPECT_TRUE(results[0][i].map == results[1][i].map) << "map, seed " << seed << " step " << i;
                EXPECT_TRUE(results[0][i].tiles == results[1][i].tiles) << "tiles, seed " << seed << " step " << i;
                EXPECT_EQ(results[0][i].pubs, results[1][i].pubs) << "pubs, seed " << seed << " step " << i;
                EXPECT_TRUE(results[0][i].screen == results[1][i].screen) << "screen, seed " << seed << " step " << i;
            }
            EXPECT_GT(results[0][8].pubs.size(), 1u);
        }
    });
}
std::vector<std::string> g_texts;
uint32_t record_text(uint32_t text) {
    const auto& t = guest::ref<match::Text>(text);
    g_texts.emplace_back(t.data.get(), size_t(t.size));
    return 0;
}
TEST_F(Play, LobbyOfAMatch) {
    play([] {
        const World world(5);
        auto* const g = run<Game*>("HGGame::construct", room<Game>());
        match::session().host_events.text = guest::cdecl_thunk<record_text>("record_text");
        const auto compare = [&]<class R, class... A>(const char* name, R (*ours)(Game*, A...), std::type_identity_t<A>... arguments) {
            g_texts.clear();
            const R wanted = run<R>(name, g, arguments...);
            const auto sent = std::exchange(g_texts, {});
            EXPECT_EQ(ours(g, arguments...), wanted) << name;
            EXPECT_EQ(g_texts, sent) << name;
            return sent.size();
        };
        const char *const level = chars("Hool Town"), *const name = chars("Big Bad John");
        for (const int32_t number : {1, 2, 4, 5}) {
            EXPECT_EQ(compare("HGGame::greet", &game::greet, number, level), 1u);
            EXPECT_EQ(compare("HGGame::tell_name", &game::tell_name, number, name), 1u);
            compare("HGGame::tell_name", &game::tell_name, number, nullptr);
            EXPECT_EQ(compare("HGGame::tell_level", &game::tell_level, level, number), 1u);
            compare("HGGame::tell_level", &game::tell_level, nullptr, number);
        }
        for (const bool on : {false, true}) EXPECT_EQ(compare("HGGame::pause_for_all", &game::pause_for_all, on), 1u);
        for (int32_t i = 0; i < 6; ++i) {
            const int32_t expected[] = {1, 2, 4, 5, 0, 0}, number = run<int32_t>("HGGame::take_place", g, i ? 2u : 1u);
            EXPECT_EQ(number, expected[i]);
        }
        for (int32_t i = 0; i < 4; ++i) run<int32_t>("HGGame::number_of_place", g, i);
        for (int32_t i = 3; i > 0; --i) run<int32_t>("HGGame::free_place", g, i);
        std::vector<std::string> sent[2];
        for (const bool ours : {false, true}) {
            const addr record = allocate(sizeof(match::Player));
            std::memset(guest::ptr<void>(record), 0, sizeof(match::Player));
            g->players[2] = record;
            g_texts.clear();
            EXPECT_EQ(ours ? game::free_place(g, 2) : run<int32_t>("HGGame::free_place", g, 2), 4);
            EXPECT_EQ(g->players[2], 0u);
            sent[ours] = g_texts;
        }
        EXPECT_EQ(sent[0], sent[1]);
        EXPECT_EQ(sent[0].size(), 1u);
        run<bool>("HGGame::end_alone", g);
        run("HGGame::play_alone", g);
        EXPECT_TRUE(g->alone && g->own_number == 1);
        run("HGGame::forget_players", g);

        auto* const listener = g->listener.get();
        auto* const mission = room<RunningMission>();
        guest::ref<addr>(0x5460a8) = guest::to_guest(mission);
        g->own_number = 2;
        for (const int32_t player : {1, 2}) for (const bool won : {true, false}) run("HGEventListener::on_end", listener, player, won, 0);
        run("HGEventListener::on_map", listener, world.files->cells.get());
        guest::ref<addr>(0x5460a8) = guest::to_guest(world.level);
    });
}
} // namespace
