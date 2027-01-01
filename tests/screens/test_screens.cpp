#include "compare/check.h"
// Menu and tutorial: the user's own program (HGN_GAME_DIR) and our functions work on the same made-up objects, and the bridge compares
// everything that they change. Here is what the recorded tours of the menu and missions do not reach.
#include "base/bindings.h"
#include "compare/crash_guards.h"
#include "compare/machine.h"
#include "game/saves.h"
#include "platform/drive.h"
#include "runtime/internal.h"
#include "runtime/sync.h"
#include "screens/bindings.h"
#include "screens/level.h"
#include "screens/lists.h"
#include "screens/statistics.h"
#include "screens/tables.h"
#include "screens/tutorial.h"
#include "ui/bindings.h"
#include "ui/buttons.h"
#include "ui/sprite.h"
#include "compare/win32/host.h"
#include <cstdlib>
#include <functional>
#include <gtest/gtest.h>
#include <map>
#include <random>
#include <set>
#include <unistd.h>
using namespace hgn;
using namespace hgn::screens;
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
    ASSERT_EQ(guest::wait_objects(threads, false, 60000), 0u);
}
const port::Binding* binding(const std::string& name) {
    static const auto table = [] {
        std::map<std::string, const port::Binding*> t;
        for (const port::Binding& b : screens::bindings()) t.emplace(b.name, &b);
        return t;
    }();
    const auto found = table.find(name);
    if (found == table.end()) { ADD_FAILURE() << "no function " << name; std::abort(); }
    return found->second;
}
template <class R = void, class... A> R run(const std::string& name, A... arguments) { // the function at its place in the program
    static const bool trace = std::getenv("HGN_TEST_TRACE");
    if (trace) std::fprintf(stderr, "%s\n", name.c_str());
    const port::Binding* const b = binding(name);
    return port::Original<R(A...)>::call(port::place(b->module, b->at), b->convention, arguments...);
}

std::mt19937 g_random;
int32_t pick(int32_t from, int32_t to) { return from + int32_t(g_random() % uint32_t(to - from + 1)); }
bool flip() { return g_random() % 2; }

template <class T> T* room() { return guest::ptr<T>(guest::alloc(sizeof(T))); }
template <class T, T* (*Construct)(T*)> T* make() { return Construct(room<T>()); }
char* chars(const char* text) {
    if (!text) return nullptr;
    char* const p = guest::ptr<char>(guest::alloc(std::strlen(text) + 1));
    std::strcpy(p, text);
    return p;
}


constexpr addr kYes = 0x431f30, kNo = 0x430a60;   // functions of the program that only answer

// An engine with a level, the menu and the session, as far as these functions look at them.
struct World {
    XIIIEngine* engine = room<XIIIEngine>();
    XIIILevel* level;
    HGMenuLevel* menu = room<HGMenuLevel>();
    match::program::Multiplayer* game = room<match::program::Multiplayer>();

    explicit World(uint32_t seed) {
        g_random.seed(seed);
        construct_animator(kProgram, engine);
        engine->table = kProgram.at(kProgram.engine);
        engine->retired.value = guest::to_guest(construct_xiii_list(kProgram, room<XIIIList>()));
        engine->graphics.value = guest::to_guest(construct_graphic_list(kProgram, room<XIIIGraphicList>()));
        level = construct_level(kProgram, room<XIIILevel>());
        level->sounds.value = guest::to_guest(construct_xiii_list(kProgram, room<XIIIList>()));
        for (const addr at : {0x546b18u, 0x545210u}) guest::ref<addr>(at) = guest::to_guest(engine);
        guest::ref<addr>(0x5460a8) = guest::to_guest(level);
        guest::ref<addr>(0x545fb4) = guest::to_guest(menu);
        guest::ref<addr>(0x5450f0) = guest::to_guest(game);
        auto* const profiles = room<ProfileList>();
        profiles->current.value = guest::to_guest(room<ProfileData>());
        menu->profiles.value = guest::to_guest(profiles);
        menu->hosts.value = guest::to_guest(construct_data_list(kProgram, room<List>()));
        menu->servers.value = guest::to_guest(static_cast<ServerList*>(construct_cell(kProgram, room<ServerList>())));
        game->alone = flip();
        // The simulation has no mission: PlanLvl1TrainTriggersNow and GetPlayerParam do nothing here.
        guest::ref<addr>(0x54b784) = kNo;
        guest::ref<addr>(0x54b708) = flip() ? kYes : kNo;
    }
    ~World() { for (const addr at : {0x546b18u, 0x545210u, 0x5460a8u, 0x545fb4u, 0x5450f0u}) guest::ref<addr>(at) = 0; }

    play::Thing* thing() const {                  // answers are chosen at random
        auto* const t = room<play::Thing>();
        auto* const info = guest::ptr<logic::ThingInfo>(guest::alloc(512));
        auto* const table = guest::ptr<addr>(guest::alloc(64 * 4));
        for (int i = 0; i < 64; ++i) table[i] = flip() ? kYes : kNo;
        info->table = guest::to_guest(table);
        info->owner = pick(0, 2);
        info->building_kind = pick(0, 4);
        t->info.value = guest::to_guest(info);
        t->action = pick(1, 3);
        t->leader_place = pick(1, 3);
        return t;
    }
};
class Screens : public testing::Test {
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
        port::install(base::bindings(), port::Mode::Native);
        port::install(ui::bindings(), port::Mode::Native);
        port::install(screens::bindings(), port::Mode::Check);
        std::set<addr> registrations;
        for (const port::Binding& b : base::bindings()) if (std::string_view(b.name).starts_with("register_") && b.module == std::string_view("hooligans")) registrations.insert(b.at);
        on_guest([&] {
            for (int i = 0; i < 2; ++i) guest::call(modules[size_t(i)].entry, {modules[size_t(i)].base, 1, 1});
            guest::call(guest::ref<addr>(0x5413d4), {}); // numbers in texts
            for (addr at = 0x528004; at < 0x52894c; at += 4) if (const addr f = guest::ref<addr>(at); registrations.contains(f)) guest::call(f, {});
            // The library's window and screen, as the program starts them.
            port::Original<void(addr)>{"xiiigame", 0x1000cf40, port::Convention::Cdecl}(0x535830);
            auto* const options = guest::ptr<addr>(guest::alloc(28));
            const addr title = guest::ref<addr>(0x52a014);
            const addr values[] = {modules[3].base, guest::to_guest(chars("")), 1, title, title, guest::ref<addr>(0x52a018), guest::ref<addr>(0x545214)};
            std::ranges::copy(values, options);
            const port::Original<int32_t(addr*, addr)> start{"xiiigame", 0x1000cd60, port::Convention::Cdecl};
            EXPECT_EQ(start(options, 0), 0);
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
constexpr uint32_t kSeeds = 60;


// ---- the tutorial ---------------------------------------------------------------------------------------
using tutorial::Step;
using tutorial::Tutorial;
const char* const kSteps[] = {"Welcome", "SelectUnit", "MoveUnit", "TrashObject", "LootShop", "Loot2ndShop", "EnterPub", "ClickHouseIcon", "BuyBeer", "Supporters", "RecruitHardcore", "ExitPub", "Assign2Leader", "NormalSupporters", "Chant",
    "CheckStatistics", "Reinforcements", "AssignNewUnits", "Run", "ThrowBricks", "Turret", "GoodLuck", "FuckYou", "TimeOut", "TimeOutMessage", "Warning1", "Warning2", "Warning3", "Warning4"};

struct Lesson : World {
    Tutorial* tutorial = room<Tutorial>();
    XIIIList* selection = construct_xiii_list(kProgram, room<XIIIList>());

    explicit Lesson(uint32_t seed) : World(seed) {
        sprite::construct(tutorial);
        tutorial->table = 0x4ec474;
        tutorial->level = pick(0, 4) ? 1 : 2;
        guest::ref<addr>(0x5451e8) = guest::to_guest(tutorial);
        guest::ref<addr>(0x5451e4) = guest::to_guest(selection);
        for (int i = pick(0, 2); i > 0; --i) {
            XIIINode* const n = construct_xiii_node(kProgram, room<XIIINode>());
            n->data = guest::to_guest(thing());
            selection->append(n);
        }
        run("HGTutorial::on_populate", tutorial);
        for (uint32_t p = 0; p < tutorial::kPermissions; ++p) tutorial::may(p) = flip();
    }
    ~Lesson() { guest::ref<addr>(0x5451e8) = guest::ref<addr>(0x5451e4) = 0; }
    void hear() const {                           // about something that the player does
        using namespace tutorial;
        constexpr int32_t kOrders[] = {3, 4, 5, 8, 19, 21, 23, 7, 1, 30};
        const logic::MoveStep step{0, 0, 0, {guest::to_guest(room<logic::Move>())}};
        auto* const s = room<logic::MoveStep>();
        *s = step;
        s->move->number = pick(0, 2);
        const uint32_t flags = uint32_t(pick(0, 31));
        const int32_t x = pick(0, 9), y = pick(0, 9);
        const auto tell = [&](const char* what, auto... a) { run<bool>(std::string("HGTutorial::tell_") + what, tutorial, a...); };
        switch (pick(0, 20)) {
        case 0: tell("begin"); break;
        case 1: tell("frame", pick(0, 3) * 100); break;
        case 2: tell("enter_or_leave", thing(), thing(), flip()); break;
        case 3: tell("arrive", thing()); break;
        case 4: tell("start_move", thing(), s); break;
        case 5: tell("scroll", x, y); break;
        case 6: tell("event6", x); break;
        case 7: tell("key", uint32_t(pick(0, 2) ? 'a' : pick(0, 1) ? 0x77 : 0x1b), flags); break;
        case 8: tell("order", kOrders[pick(0, 9)], thing(), x, flip()); break;
        case 9: tell("walk", x, y, flags); break;
        case 10: tell("event11", thing()); break;
        case 11: tell("select", thing(), flags); break;
        case 12: tell("select_box", x, y, x * 20, y * 10); break; // left, top, width, height
        case 13: tell("event14", thing(), x); break;
        case 14: tell("buy", thing(), x); break;
        case 15: tell("event16", thing(), x); break;
        case 16: tell("recruit", thing(), x); break;
        case 17: tell("click_house", thing()); break;
        case 18: tell("leave_house", thing()); break;
        case 19: tell("event20", x, y); break;
        case 20: tell("event21", x, y, x); break;
        }
    }
};
TEST_F(Screens, StepsOfTheTutorial) {
    play([] {
        for (uint32_t seed = 0; seed < kSeeds; ++seed) {
            const Lesson lesson(seed);
            for (const char* const name : kSteps) {
                Step* const s = run<Step*>(std::string("HGT1S") + name + "::next_step", static_cast<Step*>(nullptr));
                lesson.tutorial->steps->append(s);
                lesson.hear();
                run<bool>("HGTStep::is_fulfilled", s);
                run<bool>("HGTStep::has_conditions", s);
                run<const char*>("HGTStep::text", s);
                if (pick(0, 9) == 0) lesson.tutorial->steps->remove(lesson.tutorial->steps->first.get());
            }
            for (int i = 0; i < 40 && lesson.tutorial->steps; ++i) lesson.hear();
        }
    });
}
TEST_F(Screens, ATutorialFromItsStart) {
    play([] {
        for (uint32_t seed = 0; seed < kSeeds; ++seed) {
            const Lesson lesson(seed);
            for (int i = 0; i < 60; ++i) {
                run("HGTutorial::check_steps", lesson.tutorial);
                if (!lesson.tutorial->first) break;
                lesson.hear();
                if (!pick(0, 3)) run("HGTutorial::on_stop_sound", lesson.tutorial, static_cast<XIIIMediaNode*>(nullptr));
            }
            if (lesson.tutorial->steps) run("HGTutorial::stop", lesson.tutorial);
        }
    });
}
TEST_F(Screens, WarningsOfTheTutorial) {
    play([] {
        for (uint32_t seed = 0; seed < kSeeds; ++seed) {
            const Lesson lesson(seed);
            auto* const check = static_cast<tutorial::CheckObey*>(run<Step*>("HGT1SWarning1::next_step", static_cast<Step*>(nullptr)));
            check->begins = flip();
            for (int frame = 0; frame < 300; frame += pick(20, 90)) {
                run<bool>("HGT1SCheckObey::may_frame", check, frame);
                check->warnings = pick(0, 5);
                run<Step*>("HGT1SCheckObey::next_step", check);
            }
        }
    });
}

// ---- matches ---------------------------------------------------------------------------------------------
// The original writes the line into 32 bytes, whatever the title in the file of the map is.
TEST(MatchLine, ALongTitleIsCutOff) {
    EXPECT_EQ(level::match_line('2', "SMALL BRAWL", 0, 1), "2~SMALL BRAWL~0~1");
    EXPECT_EQ(level::match_line(' ', nullptr, 3, 0), " ~(null)~3~0");
    EXPECT_EQ(level::match_line('0', std::string(25, 'L').c_str(), 3, 4), "0~" + std::string(25, 'L') + "~3~4");
    for (const size_t length : {25u, 26u, 259u}) EXPECT_EQ(level::match_line('0', std::string(length, 'L').c_str(), 3, 4).size() + 1, sizeof(match::FoundHost::game)) << length;
    std::string umlauts;                          // two bytes each
    for (int i = 0; i < 25; ++i) umlauts += "\xc3\xa4";
    EXPECT_EQ(level::match_line('0', umlauts.c_str(), 3, 4).size() + 1, sizeof(match::FoundHost::game));
}
TEST_F(Screens, ALongLineOfAFileStaysInItsRoom) {
    play([] {
        struct Two { files::Path line; char behind[8]; };
        auto* const to = room<Two>();
        for (const size_t length : {0u, 11u, 259u, 260u, 5000u}) {
            const std::string content = std::string(length, 'L') + "\r\nnext";
            auto* const stream = construct_memory_stream(room<XIIIMemoryStream>());
            stream->owns = true;
            stream->size = uint32_t(content.size());
            static_cast<XIIIStream*>(stream)->open(8, 0);
            stream->write(chars(content.c_str()), uint32_t(content.size()));
            stream->position = 0;
            std::strcpy(to->behind, "behind");
            EXPECT_EQ(read_line(stream, to->line), int32_t(std::min<size_t>(length, 259)));
            EXPECT_EQ(to->line.data(), std::string(std::min<size_t>(length, 259), 'L'));
            EXPECT_STREQ(to->behind, "behind");
            EXPECT_EQ(read_line(stream, to->line), 4);
            EXPECT_STREQ(to->line.data(), "next");
        }
    });
}
TEST_F(Screens, GamesInTheNetwork) {
    play([] {
        for (uint32_t seed = 0; seed < kSeeds; ++seed) {
            const World world(seed);
            HGMenuLevel* const m = world.menu;
            auto* const typed = guest::ptr<Address>(guest::alloc(4 * sizeof(Address)));
            for (int i = 0; i < 4; ++i) for (uint8_t& part : typed[i]) part = uint8_t(pick(0, 255));
            run("HGMenuLevel::set_addresses", m, pick(-1, 4), static_cast<const Address*>(typed));
            for (int i = 0; i < 6; ++i) {
                m->typed_search = flip();
                auto* const host = room<match::FoundHost>();
                std::strcpy(host->game, "3~some match~1~2");
                const Address& a = typed[pick(0, 3)];
                EXPECT_GT(std::snprintf(host->address, sizeof host->address, "%d.%d.%d.%d", a[0], a[1], a[2], pick(0, 1) ? a[3] : 7), 6);
                host->ping = pick(0, 400);
                run("HGMenuLevel::add_host", m, static_cast<const match::FoundHost*>(host));
                run<int32_t>("HGMenuLevel::copy_addresses", m, room<Ptr<Address>>());
                if (!pick(0, 3)) run("HGMenuLevel::clear_hosts", m);
            }
        }
    });
}

// ---- the player ------------------------------------------------------------------------------------------
TEST_F(Screens, ShorterProfilesKeepCampaignProgress) {
    const auto root = std::filesystem::temp_directory_path() / ("hgn-profiles-" + std::to_string(::getpid()));
    ASSERT_TRUE(std::filesystem::create_directory(root));
    hgn::platform::set_folders({root, root});
    hgn::platform::set_commit_check(&game::check_commit);
    play([root] {
        const World world(1);
        auto* const list = world.menu->profiles.get();
        list->profiles.value = guest::to_guest(construct_xiii_list(kProgram, room<XIIIList>()));
        const auto add = [&](const char* player, const char* club) {
            auto* const p = profile_list::create_profile(nullptr);
            p->player.value = guest::to_guest(chars(player));
            p->team.value = guest::to_guest(chars(club));
            p->level = p->color1 = p->color2 = p->address_count = 0;
            p->addresses.value = 0;
            list->profiles->append(p);
            return p;
        };
        add("Other", "Rovers");
        auto* const current = add("Frederick", "Football Club");
        list->current.value = guest::to_guest(current);
        const auto save_and_read = [&](int mission, int index) {
            current->last_level = mission;
            profile_list::save(list);
            std::string why;
            const auto saved = game::read_profiles(root / "Profiles", why);
            ASSERT_TRUE(saved) << why;
            ASSERT_EQ(saved->players.size(), size_t(index + 1));
            EXPECT_EQ(saved->current, index);
            const auto& player = saved->players.back();
            EXPECT_EQ(player.name, current->player.get());
            EXPECT_EQ(player.club, current->team.get());
            EXPECT_EQ(player.unlocked_mission, mission);
        };
        save_and_read(2, 1);
        std::strcpy(current->player.get(), "Fred");
        save_and_read(3, 1);
        std::strcpy(current->team.get(), "FC");
        save_and_read(4, 1);
        list->profiles->remove_at(0);
        save_and_read(5, 0);
        save_and_read(6, 0);
    });
    hgn::platform::set_commit_check(nullptr);
    const auto& options = hgn::platform::host_options();
    hgn::platform::set_folders({options.game_dir, options.overlay_dir});
    std::filesystem::remove_all(root);
}
TEST_F(Screens, OptionsAndColoursOfThePlayer) {
    play([] {
        run("HGMenuLevel::fill_colors1");
        run("HGMenuLevel::fill_colors2");
        for (uint32_t seed = 0; seed < kSeeds; ++seed) {
            const World world(seed);
            HGMenuLevel* const m = world.menu;
            run("HGMenuLevel::set_colors", m, pick(0, 8), pick(0, 8));
            for (int i = 0; i < 8; ++i) run("HGMenuLevel::next_color", m, pick(0, 3), flip() ? 1 : -1);
            m->shirt = pick(0, 23);
            m->level_number = pick(0, 10);
            run("HGMenuLevel::choose_crowd_colors", m);
            for (const int32_t slider : {2, 3, 4, 7}) run("HGMenuLevel::set_slider", m, slider, pick(0, 100));
            for (const int32_t option : {0, 2, 9}) run("HGMenuLevel::set_option", m, option, flip());
            m->profiles->current->connection = pick(-1, 3);
            run<bool>("HGMenuLevel::shadows", m);
            run<bool>("HGMenuLevel::gore", m);
            run<double>("HGMenuLevel::effects_volume", m);
            for (const char* const name : {"scroll_speed", "game_speed", "frames_between_orders", "settings_size"}) run<int32_t>(std::string("HGMenuLevel::") + name, m);
            run("HGMenuLevel::set_objectives", m, pick(0, 9), pick(-1, 1));
            auto* const numbers = room<std::array<int32_t, 2>>();
            *numbers = {pick(-9, 9), pick(-9, 9)};
            run<int32_t>("Collection::compare_numbers", static_cast<const int32_t*>(&(*numbers)[0]), static_cast<const int32_t*>(&(*numbers)[1]));
        }
    });
}
TEST_F(Screens, ChosenLevelFileBelongsToTheFirstSelectedFilePage) {
    play([] {
        const World world(1);
        auto* const files = construct_cell(kProgram, room<XIIICell>());
        world.menu->files.value = guest::to_guest(files);
        const auto expect_file = [&](char* expected) {
            EXPECT_EQ(file_list::chosen_file(files), expected);
            EXPECT_EQ(run<char*>("HGFileListPage::chosen_file", files), expected);
            for (const auto page : {HGMenuLevel::kCreateReady, HGMenuLevel::kHosting}) {
                world.menu->page = page;
                EXPECT_EQ(run<char*>("HGMenuLevel::can_host", world.menu), expected);
            }
        };
        expect_file(nullptr);

        // A save row has its selection byte at the same offset, but is not a level file.
        auto* const save = static_cast<SavePage*>(construct_page(kProgram, room<SavePage>()));
        save->table = tables::kSavePage;
        save->chosen = true;
        auto* const first = file_list::construct(room<FileListPage>(), "First title", "", 1, "First description");
        constexpr char filename[] = "Levels\\Multiplayer\\Away match 02.lvl";
        auto* const second = file_list::construct(room<FileListPage>(), "Second title", filename, 2, "Second description");
        files->first.value = guest::to_guest(save);
        save->next.value = guest::to_guest(first);
        first->next.value = guest::to_guest(second);
        expect_file(nullptr);

        second->chosen = 0x80;
        expect_file(second->file);
        EXPECT_STREQ(file_list::chosen_file(files), filename);
        first->chosen = 1;
        expect_file(first->file);                 // an empty filename still belongs to the selected row
    });
}
// The heap of the game is not watched by a sanitizer, so the test asks for the size of the block. The original copies the new name over the
// old one without a look at that size, therefore it runs with its guard.
TEST_F(Screens, ASaveGetsALongerName) {
    play([] {
        EXPECT_TRUE(game::install_crash_guards());
        const World world(1);
        constexpr addr kNothing = 0x4211b0;       // only "ret 4": the line has no paper to print on
        constexpr uint32_t kTableBytes = (XIIIPage::kXIIIPageSlots + 1) * 4;
        const addr table = guest::alloc(kTableBytes) + 4;
        std::memcpy(guest::ptr<void>(table - 4), guest::ptr<void>(tables::kSavePage - 4), kTableBytes); // with its type, which lies in front
        guest::ref<addr>(table + XIIIPage::kPrintCentered * 4) = kNothing;
        auto* const list = static_cast<SaveList*>(construct_cell(kProgram, room<SaveList>()));
        auto* const line = static_cast<SavePage*>(construct_page(kProgram, room<SavePage>()));
        auto* const save = room<SaveNode>();
        line->table = table;
        line->chosen = true;
        line->save.value = guest::to_guest(save);
        list->first.value = guest::to_guest(line);
        for (const bool beside_original : {false, true}) {
            const addr old = guest::to_guest(chars("QUICK SAVE"));
            save->name.value = old;
            for (const char* const name : {"Quick save, but longer..", "short", "24 characters, not less."}) {
                if (beside_original) run("HGSavegameList::rename_chosen", list, static_cast<const char*>(chars(name)));
                else save_list::rename_chosen(list, name);
                EXPECT_STREQ(save->name.get(), name);
                EXPECT_GT(guest::alloc_size(save->name.value), std::strlen(name));
            }
            EXPECT_TRUE(beside_original || guest::is_released(old));
        }
        run("HGSavegameList::rename_chosen", list, static_cast<const char*>(nullptr)); // keeps its name
        EXPECT_STREQ(save->name.get(), "24 characters, not less.");
    });
}
// The arrows on the page with the statistics. The original locks a picture to see what is under the mouse, which ends a comparison, so it
// works on one arrow and ours on another one just like it.
TEST_F(Screens, ArrowsOfTheStatistics) {
    play([] {
        for (uint32_t seed = 0; seed < kSeeds; ++seed) {
            const World world(seed);
            auto* const color = room<Color>();
            const auto arrow = [&] {
                auto* const b = room<StatisticsButton>();
                button::construct(b);
                b->table = 0x4e645c;
                b->left = 40;
                b->top = 30;
                for (Ptr<XIIIPage>* const member : {&b->hilited_page, &b->down_page}) {
                    XIIIPage* const p = construct_page(kProgram, room<XIIIPage>());
                    *color = kTransparent;
                    p->paper.value = guest::to_guest(world.engine->graphics->add_filled(100, 60, color, false, 0));
                    member->value = guest::to_guest(p);
                }
                return b;
            };
            StatisticsButton *const theirs = arrow(), *const ours = arrow();
            for (int i = 0; i < 20; ++i) {        // spots that are not transparent
                const int32_t x = pick(0, 99), y = pick(0, 59);
                for (const StatisticsButton* const b : {theirs, ours}) {
                    XIIIGraphicNode* const paper = b->hilited_page->paper.get();
                    hgn::ui::platform::set_pixel_color_at(paper->create_lock(), x, y, 0);
                    paper->release_lock();
                }
            }
            for (int i = 0; i < 200; ++i) {
                auto* const input = room<Input>();
                input->x = 40 + pick(-20, 99);
                input->y = 30 + pick(-20, 59);
                const int what = pick(0, 9);
                const bool outside = input->x < 40 || input->y < 30; // there is no pixel to look at
                if (outside && what < 4) continue;
                if (what < 4) run<bool>("HGStatsScrollButton::on_mouse_move", theirs, input), statistics_button::on_mouse_move(ours, input);
                else if (what < 8) run<bool>("HGStatsScrollButton::on_mouse_up", theirs, input), statistics_button::on_mouse_up(ours, input);
                else if (what == 8) run<bool>("HGStatsScrollButton::on_mouse_leave", theirs, input), statistics_button::on_mouse_leave(ours, input);
                else run("HGStatsScrollButton::on_prevent", theirs), statistics_button::on_prevent(ours);
                EXPECT_EQ(theirs->hilited_page->prevented, ours->hilited_page->prevented) << "seed " << seed << ", input " << i;
                EXPECT_EQ(theirs->down_page->prevented, ours->down_page->prevented) << "seed " << seed << ", input " << i;
            }
        }
    });
}
// A click on them, and where there is no number of another player to show.
TEST_F(Screens, PlayersOfTheStatistics) {
    play([] {
        for (uint32_t seed = 0; seed < kSeeds; ++seed) {
            const World world(seed);
            const auto page = [&](Ptr<XIIIPage>& member) {
                XIIIPage* const p = construct_page(kProgram, room<XIIIPage>());
                member.value = guest::to_guest(p);
            };
            HGMenuLevel* const m = world.menu;
            page(m->won_picture);
            page(m->lost_picture);
            page(m->police_picture);
            for (Ptr<XIIISprite>& s : m->team_pictures) if (flip()) s.value = guest::to_guest(sprite::construct(room<XIIISprite>()));
            for (const int32_t player : {1, 2, 3, 4, 5}) run("HGMenuLevel::show_picture_statistics", m, player);
        }
    });
}
// The original locks its pictures by a way that the bridge does not repeat: it runs alone, ours after it, and their pictures are compared.
TEST_F(Screens, AMovingFlag) {
    play([] {
        const World world(1);
        namespace pixels = hgn::ui::platform;
        constexpr int32_t kSize = 98, kWidth = 65, kHeight = 170;
        auto* const color = room<Color>();
        *color = {40, 90, 200};
        const auto canvas = [&](int32_t width, int32_t height) { return world.engine->graphics->add_filled(width, height, color, false, 0); };
        XIIIGraphicNode *const from = canvas(kSize, kSize), *const theirs = canvas(kWidth, kHeight), *const ours = canvas(kWidth, kHeight);
        from->create_lock();
        for (int i = 0; i < 3000; ++i) pixels::set_pixel_color_at(from->canvas, pick(0, kSize - 1), pick(0, kSize - 1), pixels::get_color(255, uint32_t(pick(0, 1) * 200), uint32_t(pick(100, 255))));
        from->release_lock();
        int32_t different = 0, drawn = 0;
        for (int32_t step = 0; step < 24; ++step) {
            run("HGFlag::draw", static_cast<Flag*>(nullptr), step, theirs, from);
            flag::draw(nullptr, step, ours, from);
            theirs->create_lock();
            ours->create_lock();
            for (int32_t y = 0; y < kHeight; ++y)
                for (int32_t x = 0; x < kWidth; ++x) {
                    const uint32_t pixel = pixels::get_pixel_color_at(theirs->canvas, x, y);
                    different += pixel != pixels::get_pixel_color_at(ours->canvas, x, y);
                    drawn += pixel != pixels::get_color(200, 90, 40);
                }
            theirs->release_lock();
            ours->release_lock();
        }
        EXPECT_EQ(different, 0);
        EXPECT_GT(drawn, 24 * 1000);
    });
}
} // namespace
