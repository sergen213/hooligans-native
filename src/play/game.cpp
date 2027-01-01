#include "play/game.h"
#include "base/debug.h"
#include "base/stream.h"
#include "core/log.h"
#include "play/listener.h"
#include "play/loading.h"
#include "play/panels.h"
#include "play/running.h"
#include "play/shop_fronts.h"
#include "ui/media.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <strings.h>

namespace hgn::play::game {
namespace {
constexpr auto kC = port::Convention::Cdecl;
constexpr auto kThis = port::Convention::Thiscall;
// ---- the simulation
constexpr port::Original<bool()> start_logic{"hooligans", 0x433d20, kC}, stop_logic{"hooligans", 0x433d32, kC};
constexpr port::Original<bool(XIIIStream*)> load_logic{"hooligans", 0x433d26, kC}, save_logic{"hooligans", 0x433d38, kC};
constexpr port::Original<bool(void*)> add_listener{"hooligans", 0x433d2c, kC};
constexpr port::Original<bool(logic::OrderPackage*)> accept_order{"hooligans", 0x433d3e, kC};
constexpr port::Original<logic::OrderPackage*(int32_t)> surrender_order{"hooligans", 0x433d44, kC};
// ---- the menu
template <class R, class... A> using Menu = port::Original<R(XIIILevel*, A...)>;
constexpr Menu<XIIILevel*> construct_menu{"hooligans", 0x4240c0, kThis};
constexpr Menu<void, addr, bool> set_background{"hooligans", 0x424420, kThis};
constexpr Menu<void, int32_t> go_to_page{"hooligans", 0x42c850, kThis}, next_stage{"hooligans", 0x42bcc0, kThis}, show_hosts{"hooligans", 0x42b580, kThis};
constexpr Menu<void> choose_crowd_colors{"hooligans", 0x429470, kThis}, set_up_match{"hooligans", 0x42a330, kThis}, clear_guests{"hooligans", 0x42a780, kThis}, clear_hosts{"hooligans", 0x42b790, kThis},
    announce_match{"hooligans", 0x42a9a0, kThis};
constexpr Menu<int32_t> frames_between_orders{"hooligans", 0x429900, kThis}, can_host{"hooligans", 0x42e9a0, kThis};
constexpr Menu<const void*> settings{"hooligans", 0x42a2b0, kThis};
constexpr Menu<uint32_t> settings_size{"hooligans", 0x42a2d0, kThis};
constexpr Menu<void, int32_t, const char*> show_player{"hooligans", 0x42a8c0, kThis};
template <class T> T& menu_member(uint32_t at) { return guest::ref<T>(guest::to_guest(menu()) + at); }
int32_t kind_of_game() { return menu_member<int32_t>(0x395); }
int32_t menu_page() { return menu_member<int32_t>(0xee); }
XIIIGraphicNode* own_badge() { return guest::ref<Ptr<XIIIGraphicNode>>(menu_member<addr>(0x2e1) + 0x128).get(); }
constexpr int32_t kMatchPage = 6, kMissionPage = 21;
// ---- others
constexpr port::Original<XIIIObject*(void*)> construct_knowledge_listener{"hooligans", 0x478e00, kThis}, construct_task_listener{"hooligans", 0x478ac0, kThis};
constexpr port::Original<uint32_t()> random_state{"hooligans", 0x459560, kC};
constexpr port::Original<bool(uint32_t)> close_connection{"xiiiconnection", 0x10001760, kC};
constexpr port::Original<addr(const char*, bool)> open_archive{"xiiigame", 0x1001a5e0, kC};
constexpr port::Original<addr(const char*)> create_archive{"xiiigame", 0x1001a850, kC};
constexpr port::Original<void(addr, char*)> get_archive_name{"xiiigame", 0x1001b7b0, kC};
constexpr port::Original<bool(addr)> close_archive{"xiiigame", 0x1001aa00, kC};
constexpr port::Original<addr(addr, const char*, int32_t*)> append_file{"xiiigame", 0x1001b1e0, kC};
constexpr port::Original<bool(addr, uint32_t)> end_file{"xiiigame", 0x1001b2d0, kC};
constexpr port::Original<bool(const char*)> remove_file{"xiiigame", 0x10018530, kC};
constexpr port::Original<bool(int32_t, char*)> get_folder_name{"xiiigame", 0x10016db0, kC};
constexpr port::Original<bool(const char*, const char*, char*)> append_to_path{"xiiigame", 0x10018450, kC};
constexpr port::Original<void(void*)> get_local_clock{"xiiigame", 0x1001b8c0, kC};

struct Path { char text[260]; };
template <class T, class Construct> T* make(Construct construct, uint32_t size = sizeof(T)) {
    auto* const object = guest::ptr<T>(allocate(size));
    return object ? construct(object) : nullptr;
}
struct MissionArchive {
    addr handle;
    XIIIFileStream* stream = nullptr;

    ~MissionArchive() {
        destroy_object(stream);
        if (handle) close_archive(handle);
    }
};
// The exchange of the badges before a match.
void forget_badges() {
    std::memset(guest::ptr<void>(kProgram.at(0x5450d0)), 0, 32);
    std::memset(guest::ptr<void>(kProgram.at(0x545148)), 0, 32);
}
void forget_match() {
    forget_badges();
    guest::ref<addr>(kProgram.at(0x545184)) = 0;
    guest::ref<bool>(kProgram.at(0x545188)) = false;
    guest::ref<bool>(kProgram.at(0x529050)) = true; // a guest waits for his number
}
match::Callbacks* callbacks() {
    auto* const c = guest::ptr<match::Callbacks>(kProgram.at(0x545170));
    auto* const functions = reinterpret_cast<addr*>(c);
    functions[0] = port::place("hooligans", 0x4059a0);
    functions[1] = port::place("hooligans", 0x4059b0);
    return c;
}
match::LobbyEvents* lobby_events() {
    auto* const e = guest::ptr<match::LobbyEvents>(kProgram.at(0x545178));
    *e = {port::place("hooligans", 0x405ab0), port::place("hooligans", 0x405c80), port::place("hooligans", 0x405e00)};
    return e;
}
int32_t number(int32_t place) { return guest::ref<int32_t>(kProgram.at(0x529058) + uint32_t(place) * 4); }
void leave_everything(Game* g) {
    if (g->hosting) close(g);
    if (g->guest) leave(g);
    if (g->alone) g->alone = false;
}
template <class... A> bool send(const char* format, A... arguments) { // with the zero at the end
    const port::Temporary<Path> text;
    std::snprintf(text->text, sizeof(Path), format, arguments...);
    const port::Temporary<match::Text> t;
    t->size = int32_t(std::strlen(text->text)) + 1;
    t->data.value = guest::to_guest(text->text);
    match::send_to_guests(&*t);
    return true;
}
void tell_disconnected(const char* name) {
    static_cast<XIIIMediaNode*>(files()->sounds->add_loaded(program_text(0x529834)))->play(nullptr);
    const port::Temporary<Path> text;
    std::snprintf(text->text, sizeof(Path), "*** %s DISCONNECTED", name);
    panels::show_message(panels::extension(), text->text, the()->own_number);
}
} // namespace

// ---- the program -------------------------------------------------------------------------------------------
void on_populate(XIIIEngine* e) {
    debug("Starting Hooligans - Compiled on {} {}\n", "Dec  2 2001", "19:03:27");
    call(the_engine(), XIIIEngine::kCreateSystemFont);
    call(e, XIIIEngine::kSetFramesPerPulse, 24);
    variable<MissionLevel>(0x5460a8).value = 0;
    variable<Game>(0x5450f0).value = guest::to_guest(make<Game>([](Game* g) { return construct(g); }));
    constexpr uint32_t kMenuSize = 0x605;
    variable<XIIILevel>(0x545fb4).value = guest::to_guest(make<XIIILevel>([](XIIILevel* l) { return construct_menu(l); }, kMenuSize));
    e->append(menu());
    call(e, XIIIEngine::kSelectLevel, menu());
}
void on_free(XIIIEngine*) {
    call(the(), 0);                               // its destructor
    guest::free(variable<Game>(0x5450f0).value);
}
Game* construct(Game* g) {
    g->table = port::place("hooligans", tables::kGame);
    g->has_restarted = false;
    variable<Game>(0x5450f0).value = guest::to_guest(g);
    g->logic_data = g->mastermind_data = g->bots_data = 0;
    g->logic_size = g->mastermind_size = g->bots_size = 0;
    g->listener.value = guest::to_guest(make<XIIINode>([](XIIINode* n) { return listener::construct(n); }));
    g->knowledge_listener.value = guest::to_guest(make<XIIIObject>([](XIIIObject* o) { return construct_knowledge_listener(o); }, 0x30));
    g->task_listener.value = guest::to_guest(make<XIIIObject>([](XIIIObject* o) { return construct_task_listener(o); }, 0x2c));
    g->leaving = g->finished = false;
    g->search.value = 0;
    g->own_number = 0;
    std::ranges::fill(g->players, 0);
    g->alone = g->hosting = g->guest = false;
    forget_match();
    return g;
}
void destruct(Game* g) {
    for (XIIIObject* const l : {static_cast<XIIIObject*>(g->listener.get()), g->knowledge_listener.get(), g->task_listener.get()}) destroy_object(l);
}

// ---- a mission from its start to its end ----------------------------------------------------------------------
void forget_players(Game* g) {
    if (g->search) destroy_object(g->search.get());
    g->search.value = 0;
    g->own_number = 0;
    std::ranges::fill(g->players, 0);
    g->alone = g->hosting = g->guest = false;
    forget_match();
}
void begin(Game* g) {
    if (g->hosting) tell_level(g, g->level_name, kind_of_game());
    match::Callbacks* const c = callbacks();
    destroy_object(g->search.get());
    if (!g->guest) match::start_game(c);
    g->leaving = g->finished = false;
}
bool load_level(Game* g) {
    load(g, *g->saved_path ? g->saved_path : g->level_path);
    start_logic();
    call(engine(), XIIIEngine::kSelectLevel, files());
    return true;
}
bool start_mission(Game* g) {
    panels::begin_mission(panels::extension());
    add_listener(g->listener.get());
    files()->player = g->own_number;
    if (g->alone) {
        add_listener(g->knowledge_listener.get());
        loading::load_opponents(files(), g->mastermind_data, g->mastermind_size);
        const auto set = [](XIIIObject* listener, uint32_t at, const auto& value) { guest::ref<addr>(guest::to_guest(listener) + at) = value.value; };
        set(g->knowledge_listener.get(), 0x2c, files()->bots);
        set(g->knowledge_listener.get(), 0x28, files()->mastermind);
        add_listener(g->task_listener.get());
        set(g->task_listener.get(), 0x28, files()->bots);
        for (XIIINode* bot = files()->bots->first.get(); bot; bot = bot->next.get()) guest::ref<addr>(guest::to_guest(bot) + 0x38) = port::place("hooligans", 0x471e10); // match::give_order
    }
    auto* const stream = make<XIIIMemoryStream>([](XIIIMemoryStream* s) { return construct_memory_stream(s); });
    if (g->logic_data) stream->open(guest::ptr<void>(g->logic_data), g->logic_size, 1, 0);
    else stream->open(guest::ptr<void>(files()->logic_data), files()->logic_size, 1, 0);
    load_logic(stream);
    stream->close();
    destroy_object(stream);
    if (g->logic_data) {
        guest::free(g->logic_data);
        g->logic_data = 0;
        g->logic_size = 0;
    }
    if (g->look_x == -1) loading::start_place(files(), files()->player, &g->look_x, &g->look_y);
    call(the_mission(), MissionLevel::kLookAt, int32_t(g->look_x), int32_t(g->look_y));
    set_up_match(menu());
    return true;
}
bool create_mission(Game* g) {
    if (engine()->level.get() == the_mission()) call(the_mission(), XIIILevel::kSetLeaveMode, XIIILevel::kDestroy);
    else if (the_mission()) destroy_object(the_mission());
    RunningMission* const m = make<RunningMission>([](RunningMission* l) { return running::construct(l); });
    variable<XIIILevel>(0x5460a8).value = guest::to_guest(m);
    engine()->append(m);
    call(engine(), XIIIEngine::kSelectLevel, m);
    g->look_x = g->look_y = -1;
    return true;
}
bool end_mission() {
    if (!the_mission()) return true;
    stop_logic();
    destroy(variable<MissionFiles>(0x5460ac));
    if (engine()->level.get() == the_mission()) { // it is destroyed when the engine goes to the next level
        call(the_mission(), XIIILevel::kSetLeaveMode, XIIILevel::kDestroy);
        return true;
    }
    destroy(variable<MissionLevel>(0x5460a8));
    return true;
}
bool end(Game* g) {
    leave_everything(g);
    match::end_exchange();
    end_mission();
    engine()->show_cursor(true);
    return true;
}
bool quit(Game* g) {
    leave_everything(g);
    end_mission();
    if (menu()) call(menu(), XIIILevel::kSetLeaveMode, XIIILevel::kDestroy);
    debug("(INT) Hooligans is exiting\n");
    engine()->debug_and_exit();
    return true;
}
bool open_page(bool with_picture, int32_t, int32_t, int32_t page) {
    if (with_picture) {
        XIIIGraphicNode* const picture = mission::draw_screen(the_mission());
        set_background(menu(), picture->data, true);
        destroy_object(picture);
    } else {
        set_background(menu(), menu_member<addr>(0x155), false);
    }
    go_to_page(menu(), page);
    if (the_mission()) {
        call(the_mission(), XIIILevel::kSetLeaveMode, with_picture ? XIIILevel::kPause : XIIILevel::kDestroy);
        if (!with_picture) variable<MissionLevel>(0x5460a8).value = 0;
    }
    call(engine(), XIIIEngine::kSelectLevel, menu());
    return true;
}
bool give_order(void* package) {
    if (!package) return false;
    match::give_order(static_cast<logic::OrderPackage*>(package));
    return true;
}

// ---- saved missions --------------------------------------------------------------------------------------------
bool save(Game* g, uint32_t level, const char* name, const char* file) {
    const port::Temporary<Path> path, line;
    get_folder_name(1, path->text);
    append_to_path(path->text, program_text(0x529470), path->text);
    append_to_path(path->text, file, path->text);
    std::strncat(path->text, ".x13", sizeof(Path) - std::strlen(path->text) - 1);
    remove_file(path->text);
    const addr archive = create_archive(path->text);
    if (!archive) {
        debug("(INT) Couldn't open game {} for writing\n", path->text);
        return false;
    }
    XIIIFileStream* const stream = make<XIIIFileStream>(construct_file_stream);
    stream->open_compound(archive);
    const auto write_part = [&](addr part, auto write) {
        const port::Temporary<int32_t> start;
        const addr handle = append_file(archive, program_text(part), &*start);
        if (!handle) {
            debug("(INT) Couldn't append {} to {}\n", program_text(part), file);
            return false;
        }
        if (!write()) {
            debug("(INT) Couldn't write {} to game {}\n", program_text(part), file);
            return false;
        }
        end_file(archive, uint32_t(platform::seek_file(handle, 0, 1) - *start));
        return true;
    };
    const auto write_head = [&] {
        stream->write_chars(g->level_name, true);
        stream->write_integer(level);
        stream->write_chars(name, true);
        const port::Temporary<Point> middle;
        view_port::middle(view().get(), &middle->x, &middle->y);
        std::snprintf(line->text, sizeof(Path), "%d %d", middle->x, middle->y);
        stream->write_chars(line->text, true);
        struct Clock { uint16_t parts[8]; };
        constexpr uint32_t kStoredBytes = 10;
        const port::Temporary<Clock> now;
        const port::Temporary<uint32_t> done;
        get_local_clock(&*now);
        stream->write_some(&*now, kStoredBytes, &*done);
        return true;
    };
    const bool good = write_part(0x529470, write_head) && write_part(0x529408, [&] { return save_logic(stream); })
        && write_part(0x5293b0, [&] { return save_object(kProgram, files()->mastermind.get(), stream, false); })
        && write_part(0x529354, [&] { return save_object(kProgram, files()->bots.get(), stream, false); });
    destroy_object(stream);
    close_archive(archive);
    return good;
}
bool read_part(const char* name, addr archive, addr* data, uint32_t* size) {
    // Unlike the outer stream, the original releases this one only on success.
    XIIIFileStream* const stream = make<XIIIFileStream>(construct_file_stream);
    const port::Temporary<Path> archive_name;
    get_archive_name(archive, archive_name->text);
    stream->open_compound(archive);
    const port::Temporary<int32_t> position;
    if (!platform::lookup_compound(archive, name, &*position, size)) {
        debug("(INT) Couldn't find {} in game {}\n", name, archive_name->text);
        return false;
    }
    if (*data) guest::free(*data);
    *data = allocate(*size);
    if (!stream->read(guest::ptr<void>(*data), *size)) {
        debug("(INT) Couldn't read {} from game {}\n", name, archive_name->text);
        return false;
    }
    destroy_object(stream);
    return true;
}
bool load(Game* g, const char* path) {            // also a mission at its start: then the file is that of the level
    choose_crowd_colors(menu());
    const LogOnUnwind failure("loading game", path);
    const port::Temporary<Path> title;
    int32_t look_x = -1, look_y = -1;
    {
        MissionArchive archive{open_archive(path, false)};
        if (!archive.handle) {
            debug("(INT) Couldn't open savegame {} for reading\n", path);
            return false;
        }
        archive.stream = make<XIIIFileStream>(construct_file_stream);
        archive.stream->open_compound(archive.handle);
        const port::Temporary<int32_t> position;
        const port::Temporary<uint32_t> size;
        if (platform::lookup_compound(archive.handle, program_text(0x529470), &*position, &*size)) {
            const port::Temporary<int32_t> level;
            const port::Temporary<Path> line;
            archive.stream->read_line(title->text);
            archive.stream->read_integer(&*level);
            archive.stream->read_line(line->text); // the name that the player has given
            archive.stream->read_line(line->text);
            std::sscanf(line->text, "%d%d", &look_x, &look_y);
        } else {
            std::strcpy(title->text, g->level_name);
        }
        if (!read_part(program_text(0x529408), archive.handle, &g->logic_data, &g->logic_size)) return false;
        // Each computer-player part has its own handler. Even a short read of the first must not skip the second.
        const auto read_optional = [&](const char* name, addr& data, uint32_t& bytes) {
            data = bytes = 0;
            if (!read_part(name, archive.handle, &data, &bytes)) data = bytes = 0;
        };
        read_optional(program_text(0x5293b0), g->mastermind_data, g->mastermind_size);
        read_optional(program_text(0x529354), g->bots_data, g->bots_size);
    }
    if (files() && files()->title && !strcasecmp(files()->title.get(), title->text)) { // the same map: its files are still there
        g->has_restarted = true;
        create_mission(g);
    } else {
        create_mission(g);
        destroy(variable<MissionFiles>(0x5460ac));
        auto* const f = guest::ptr<MissionFiles>(allocate(sizeof(MissionFiles)));
        if (f) {
            construct_level(kProgram, f);
            use_table(f, tables::kMissionFiles);
            f->player = 0;
            std::memset(f->unknown_98, 0, sizeof f->unknown_98);
            f->map.value = f->gore.value = f->circles.value = f->tiles.value = f->cells.value = f->logic_data = 0;
            f->logic_size = 0;
            f->minimap.value = f->bots.value = f->mastermind.value = f->title.value = 0;
            f->player_count = 0;
            f->has_mastermind = true;
        }
        variable<MissionFiles>(0x5460ac).value = guest::to_guest(f);
        engine()->append(f);
        if (f->title) guest::free(f->title.value);
        f->title.value = allocate(uint32_t(std::strlen(title->text)) + 1);
        std::strcpy(guest::ptr<char>(f->title.value), title->text);
        std::strcpy(f->file, g->level_path);
        f->has_mastermind = g->alone;
        call(f, XIIILevel::kSetLeaveMode, XIIILevel::kPause);
        call(engine(), XIIIEngine::kSelectLevel, f);
    }
    g->look_x = look_x;
    g->look_y = look_y;
    return true;
}

// ---- matches ---------------------------------------------------------------------------------------------------
void play_alone(Game* g) {
    leave_everything(g);
    g->alone = true;
    g->own_number = 1;
}
bool end_alone(Game* g) {
    g->alone = false;
    return true;
}
int32_t take_place(Game* g, addr player) {
    for (int32_t i = 0; i < Game::kPlaces; ++i) if (!g->players[i]) {
        g->players[i] = player;
        return number(i);
    }
    return 0;
}
int32_t free_place(Game* g, int32_t place) {
    addr& p = g->players[place];
    if (p > 10) {
        send("9 %1d", number(place));
        match::send_guest_away(guest::ptr<match::Player>(p));
        guest::free(p);
    }
    p = 0;
    return number(place);
}
int32_t number_of_place(Game*, int32_t place) { return number(place); }
bool host(Game* g, const char* game_name, const char* player) {
    clear_guests(menu());
    leave_everything(g);
    g->hosting = true;
    g->finished = false;
    const port::Temporary<match::FoundHost> h;
    std::strcpy(h->game, game_name);
    std::strcpy(h->player, player);
    std::strcpy(g->own_name, player);
    h->port = 0;
    match::LobbyEvents* const events = lobby_events();
    match::open_match(events, &*h, frames_between_orders(menu()));
    tell_level(g, nullptr, 0);
    std::ranges::fill(g->players, 0);
    g->own_number = take_place(g, Game::kHostHimself);
    g->hosting = true;
    return true;
}
bool close(Game* g) {
    match::close_match();
    g->hosting = false;
    return true;
}
void rename(Game*, const char* line) {
    char* const kept = guest::ptr<char>(kProgram.at(0x5450f8));
    std::strcpy(kept, line);
    match::rename_match(kept);
}
bool browse(Game* g, const char* player) {
    g->alone = false;
    if (g->hosting) close(g);
    if (g->guest) leave(g);
    clear_guests(menu());
    g->guest = true;
    const port::Temporary<match::Player> own;
    std::strcpy(own->name, player);
    auto* const search = guest::ptr<match::SearchEvents>(kProgram.at(0x545168));
    *search = {port::place("hooligans", 0x406320), port::place("hooligans", 0x4063d0)}; // match::show_found_host, host_is_gone
    match::LobbyEvents* const events = lobby_events();
    match::prepare_guest(search, events, callbacks(), &*own);
    return true;
}
bool leave(Game* g) {
    g->leaving = true;
    match::leave_match();
    g->guest = false;
    if (g->search) destroy_object(g->search.get());
    g->search.value = 0;
    return true;
}
void choose_badges(Game*, int32_t badge) {        // of the player and of the computer
    shop_fronts::set_badge(shop_fronts::all(), 1, own_badge());
    const port::Temporary<Path> name;
    std::snprintf(name->text, sizeof(Path), "botlogo%d", badge + 1);
    shop_fronts::set_badge(shop_fronts::all(), 2, menu()->graphics->add_file(name->text));
}
bool pause_for_all(Game*, bool on) { return send("5 %c", on ? 'P' : 'R'); }
bool greet(Game*, int32_t player, const char* name) { return send("1 %d %d %s", player, random_state(), name); }
bool tell_level(Game*, const char* name, int32_t kind) { return name && send("2 %d %s", kind, name); }
bool run_match(Game* g) {
    constexpr int32_t kPlay = 5, kBadges = 6;
    if (Game::kPlaces - std::ranges::count(g->players, 0u) <= 1) {
        shop_fronts::set_badge(shop_fronts::all(), 1, own_badge());
        next_stage(menu(), kPlay);
        return true;
    }
    forget_badges();
    auto* const counters = guest::ptr<int32_t>(kProgram.at(0x545190)); // announced, blocks, complete, unused, answers, pictures
    for (int32_t i = 0; i < 6; ++i) counters[i] = i < 4;
    constexpr int32_t kBytes = 9;
    const addr message = allocate(kBytes);        // is not given back, a fault of the original
    auto* const text = guest::ptr<char>(message);
    std::snprintf(text, kBytes, "%1d %1d %1d", kBadges, 0, 1);
    text[kBytes - 1] = guest::ref<char>(kProgram.at(0x5451a8));
    const port::Temporary<match::Text> t;
    *t = {kBytes, {message}};
    match::send_to_guests(&*t);
    return true;
}
bool tell_name(Game*, int32_t player, const char* name) {
    if (!name) return false;
    int32_t place = 0;
    while (place < Game::kPlaces - 1 && number(place) != player) ++place;
    const port::Temporary<Path> text;
    std::snprintf(text->text, sizeof(Path), "3 %d %s", place, name);
    const int32_t size = int32_t(std::strlen(text->text)) + 1;
    for (int32_t i = 4; i < size; ++i) if (text->text[i] == ' ') text->text[i] = '|';
    const port::Temporary<match::Text> t;
    *t = {size, {guest::to_guest(text->text)}};
    match::send_to_guests(&*t);
    return true;
}
namespace {
void end_search_later(Game* g, uint32_t steps) {
    auto* const cell = static_cast<XIIICell*>(menu()->first.get());
    XIIICommandList* const commands = cell->commands.get();
    call(commands, XIIICommandList::kSetOnce, true);
    auto* const command = make<XIIICommandNode>([](XIIICommandNode* c) { return construct_command_node(kProgram, c); });
    if (command) use_table(command, tables::kFindHostsCommand);
    g->search.value = guest::to_guest(commands->add_user(guest::ref<uint32_t>(menu_member<addr>(0x94) + 0x34) + steps, command));
}
void search_at(const char* address) {
    const port::Temporary<match::FoundHost> h;
    std::strcpy(h->address, address);
    constexpr uint32_t kPort = 13013;
    h->port = kPort;
    match::search_address(&*h);
}
} // namespace
bool search_network(Game* g) {
    end_search_later(g, 48);
    match::search_network();
    return true;
}
void on_search_ends(XIIINode*) {
    match::show_hosts();
    show_hosts(menu(), 1);
    the()->search.value = 0;
}
bool search_address(Game* g, const char* address) {
    clear_hosts(menu());
    end_search_later(g, 24);
    search_at(address);
    return true;
}
bool ask_address(Game*, const char* address) {
    search_at(address);
    return true;
}
bool join(Game*, const match::FoundHost* h) {
    guest::ref<bool>(kProgram.at(0x529050)) = true;
    match::join_match(h, guest::ptr<match::Callbacks>(kProgram.at(0x545170)));
    return true;
}
bool load_running_level() { return load_level(the()); }
void carry_out(logic::OrderPackage* package) {
    accept_order(package);
    constexpr int16_t kSurrender = 0x39;
    const addr at = guest::to_guest(package);
    if (guest::ref<int16_t>(at) != kSurrender || menu_page() != kMissionPage) return;
    const int32_t player = guest::ref<int32_t>(guest::ref<addr>(at + 2));
    tell_disconnected(menu_member<Ptr<const char>>(0x524 + uint32_t(player < 4 ? player - 1 : player - 2) * 4).get());
}
void on_player_joined(const match::Player* player) {
    Game* const g = the();
    if (!g->hosting) return;
    const addr kept = allocate(sizeof(match::Player));
    std::memcpy(guest::ptr<void>(kept), player, sizeof(match::Player));
    const int32_t n = take_place(g, kept);        // without a place the record is lost, a fault of the original
    greet(g, n, player->name);
    const int32_t kind = kind_of_game();
    if (const auto* const name = guest::ptr<const char>(uint32_t(can_host(menu())))) tell_level(g, name, kind);
    const uint32_t bytes = settings_size(menu());
    if (const void* const from = settings(menu()); from && bytes) {
        constexpr uint32_t kHead = 11;
        const port::Temporary<Path> text;
        std::snprintf(text->text, sizeof(Path), "4 %d %d", kind, bytes);
        std::memcpy(text->text + kHead, from, bytes);
        const port::Temporary<match::Text> t;
        *t = {int32_t(bytes + kHead), {guest::to_guest(text->text)}};
        match::send_to_guests(&*t);
    }
    const addr name = allocate(uint32_t(std::strlen(player->name)) + 1);
    std::strcpy(guest::ptr<char>(name), player->name);
    show_player(menu(), n, guest::ptr<const char>(name));
    announce_match(menu());
}
void on_player_left(const match::Player* player) {
    Game* const g = the();
    if (!g->hosting) return;
    int32_t n = 0;
    for (int32_t i = 0; i < Game::kPlaces && !n; ++i) {
        if (g->players[i] <= 10 || guest::ptr<match::Player>(g->players[i])->connection != player->connection) continue;
        show_player(menu(), number(i), guest::ptr<const char>(kProgram.at(0x5451a8)));
        g->players[i] = 0;
        n = number(i);
    }
    if (!n) return;
    close_connection(player->connection);
    if (menu_page() != kMatchPage) return announce_match(menu());
    if (g->finished) return;
    if (auto* const order = surrender_order(n)) match::give_order(order);
    tell_disconnected(player->name);
}
} // namespace hgn::play::game
