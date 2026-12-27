// Settings, regions, and what the handlers of the program hear: random events for the window of the original and for our queue.
#include "original.h"
#include "platform/events.h"
#include "platform/input.h"
#include "platform/names.h"
#include "platform/pointer.h"
#include "platform/program.h"
#include "platform/report.h"
#include "platform/screen.h"
#include <map>
#include <random>
#include <utility>

namespace hgn::platform::test {
namespace {
struct Heard { int handler; InputEvent event; };
bool operator==(const Heard& a, const Heard& b) { return a.handler == b.handler && std::memcmp(&a.event, &b.event, sizeof(InputEvent)) == 0; }
std::vector<Heard>* g_heard = nullptr;
std::mt19937* g_answers = nullptr;                // the same series for both sides
template <int Handler> uint32_t hear(InputEvent* e) {
    g_heard->push_back({Handler, *e});
    return (*g_answers)() % 4 == 0;               // sometimes the event is used up
}
template <int... I> void fill(InputHandlers& h, std::integer_sequence<int, I...>) {
    addr* const table = &h.key_down;
    ((table[I] = guest::cdecl_thunk<&hear<I>>("handler")), ...);
}
template <class T> T& old(addr at) { return guest::ref<T>(port::place("xiiigame", at)); }
std::string show(const std::vector<Heard>& list, size_t i) {
    if (i >= list.size()) return "nothing";
    const Heard& h = list[i];
    return std::format("handler {} owner {} key {:#x} flags {:#x} at {}, {}", h.handler, h.event.owner, h.event.key, h.event.flags, h.event.x, h.event.y);
}
void compare_settings(const std::string& text) {
    SCOPED_TRACE(text);
    const std::pair<addr, const Path*> kFolders[] = {{0x10047b98, &g_folder_names.program}, {0x10045c38, &g_folder_names.disc}, {0x10047988, &g_folder_names.graphic},
        {0x100457b8, &g_folder_names.sound}, {0x10047a90, &g_folder_names.movie}, {0x10047430, &g_folder_names.compound}, {0x10045a18, &g_folder_names.standard},
        {0x10045d88, &g_folder_names.shared}, {0x10045b20, &g_movie_ending}};
    for (const auto& [at, ours] : kFolders) EXPECT_STREQ(&old<char>(at), ours->data()) << std::hex << at;
    EXPECT_EQ(old<int32_t>(0x10047d04), g_screen_width);
    EXPECT_EQ(old<int32_t>(0x10047d08), g_screen_height);
    EXPECT_EQ(old<int32_t>(0x10047d0c), g_bits_per_pixel);
    EXPECT_EQ(old<bool>(0x10047d5c), g_draw_in_video_memory);
    EXPECT_EQ(old<bool>(0x10047e0c), g_blend_directly);
    EXPECT_EQ(old<uint32_t>(0x10047df4), g_custom_types);
    EXPECT_EQ(original<int()>(0x10002b80)(), int(get_debug_mode()));
    EXPECT_EQ(original<int()>(0x10002c30)(), get_debug_level());
    const auto& types = old<std::array<FileType, kFileTypes>>(0x10046010);
    const auto text_of = [](const Ptr<char>& t) { return std::string(t ? t.get() : "(none)"); };
    for (uint32_t i = 0; i < kFileTypes; ++i) {
        const FileType &a = types[i], &b = g_file_types[i];
        EXPECT_EQ(text_of(a.ending), text_of(b.ending)) << i;
        EXPECT_EQ(text_of(a.name), text_of(b.name)) << i;
        EXPECT_EQ(text_of(a.icon_name), text_of(b.icon_name)) << i;
        EXPECT_EQ(text_of(a.description), text_of(b.description)) << i;
    }
}
const std::string kScreen = "[DirectDraw]\r\nScreenWidth=800\r\nScreenHeight=600\r\nBitsPerPixel=16\r\n";
} // namespace

TEST_F(Original, SettingsOfTheGame) { play([] { compare_settings("the usual ones"); }); }
TEST_F(Original, SettingsWithoutSource) {
    write_settings(kScreen);
    play([] { compare_settings("no source"); });
}
TEST_F(Original, SettingsFromDisc) {
    write_settings(kScreen + "VideoDrawing=True\r\nDirectBlending=1\r\n[Source]\r\nMovie=CDROM\r\nGraphic=cdrom\r\nSound=Program\r\nCompound=CDROM\r\n[Extensions]\r\nMovie=MPG\r\n");
    play([] { compare_settings("disc"); });
}
TEST_F(Original, SettingsWithTypesAndDebugFile) {
    write_settings(kScreen + "[Debug]\r\nMode=append\r\nLevel=Extended\r\nFlush=3\r\n[Source]\r\nMovie=Shared\r\nGraphic=Shared\r\nShared=C:\\Hooligans\\save\r\nDefault=C:\\Hooligans\\save\r\n"
        "[Extensions]\r\nMovie=xyz\r\n255=DEF\r\n254=abc\r\n252=no\r\n[Names]\r\n254=Letters\r\n[Icons]\r\n255=J\r\n254=K\r\n[Descriptions]\r\n255=Some Files\r\n254=x\r\n");
    play([] {
        compare_settings("types");
        debug_message("one\ntwo\n");
        EXPECT_TRUE(debug_file_open());
    });
}
TEST_F(Original, ControlKeys) {
    play([] {
        const Text a, b;
        auto &x = a.as<std::array<uint32_t, 2>>(), &y = b.as<std::array<uint32_t, 2>>();
        for (uint32_t key = 0; key < 256; ++key)
            for (uint32_t flags = 0; flags < 128; ++flags) {
                x = y = {7, 7};
                ASSERT_EQ(original<bool(uint32_t, uint32_t, uint32_t*, uint32_t*)>(0x1001a330)(key, flags, &x[0], &x[1]), map_control_keys(key, flags, &y[0], &y[1])) << key;
                ASSERT_EQ(x, y) << key << " " << flags;
            }
        for (uint32_t i = 0; i < 3; ++i) {
            EXPECT_EQ(original<bool(uint32_t)>(0x10015050)(i), valid_joystick(i));
            EXPECT_EQ(original<addr(uint32_t)>(0x10015070)(i), create_joystick(i));
        }
        EXPECT_EQ(original<uint32_t()>(0x10015040)(), supported_joysticks());
        EXPECT_EQ(original<uint32_t(addr, uint32_t)>(0x10015200)(0, 2), set_joystick_emulation(0, 2));
    });
}
TEST_F(Original, Input) {
    play([] {
        std::vector<Heard> theirs, ours;
        std::mt19937 random(12), answers_a(13), answers_b(13);
        const Text table;
        fill(table.as<InputHandlers>(), std::make_integer_sequence<int, 13>());
        original<void(InputHandlers*)>(0x10014860)(&table.as<InputHandlers>());
        set_input_handlers(&table.as<InputHandlers>());
        original<void()>(0x10014890)();
        start_input();
        const auto between = [&](int low, int high) { return low + int(random() % uint32_t(high - low + 1)); };
        // Both are in the state between two steps: a running timer, the window in front
        old<uint8_t>(0x10047cec) = old<uint8_t>(0x10047cf0) = old<uint8_t>(0x10047cf4) = 1;
        old<addr>(0x10047de4) = guest::to_guest(make<Timer>());
        old<Ptr<Timer>>(0x10047de4)->running = true;
        const addr window = old<addr>(0x10047ce4), procedure = guest::find_export("user32", "GetWindowLongA");
        const addr handle_message = guest::call(procedure, {window, uint32_t(-4)});
        ASSERT_NE(handle_message, 0u);

        const auto run_theirs = [&](auto&& f) { g_heard = &theirs; g_answers = &answers_a; f(); };
        const auto run_ours = [&](auto&& f) { g_heard = &ours; g_answers = &answers_b; f(); };
        std::vector<std::pair<Region*, Region*>> regions;
        for (int i = 0; i < 6000; ++i) {
            const int x = between(0, 220), y = between(0, 160);
            const uint32_t flags = random() % 16;
            uint32_t message = 0, wparam = 0;
            const int what = between(0, 19);
            const std::string step = std::format("step {} kind {}", i, what);
            switch (what) {
            case 0: if (regions.size() < 8) {
                const int l = between(-20, 200), t = between(-20, 150), w = between(0, 120), h = between(0, 100);
                const uint32_t owner = uint32_t(i);
                regions.emplace_back(original<Region*(addr, int, int, int, int)>(0x100148b0)(owner, l, t, w, h), create_region(owner, l, t, w, h));
                break;
            } [[fallthrough]];
            case 1: if (!regions.empty()) {
                const size_t k = random() % regions.size();
                const auto [p, q] = regions[k];
                if (random() % 3 == 0) { original<void(Region*)>(0x100149c0)(p); destroy_region(q); regions.erase(regions.begin() + ptrdiff_t(k)); }
                else if (random() % 2) { original<void(Region*)>(0x10014c60)(p); order_region(q); }
                else { const int w = between(0, 150), h = between(0, 100); original<void(Region*, int, int, int, int)>(0x10014a30)(p, x, y, w, h); move_region(q, x, y, w, h); }
                break;
            } break;
            case 2: run_theirs([&] { original<void()>(0x1000daa0)(); }); run_ours([] { tell_new_regions(); }); break;
            case 3: case 4: case 5: case 6: case 7: message = 0x200; wparam = flags; run_ours([&] { send_mouse_move(flags, x, y); }); break;
            case 8: case 9: case 10: case 11: case 12: case 13: case 14: {
                constexpr uint32_t kMessages[] = {0x201, 0x204, 0x207}, kButtons[] = {kLeftButton, kRightButton, kMiddleButton};
                const size_t b = random() % 5 ? 0 : random() % 3;
                const bool down = what % 2 == 0;
                const int32_t mx = g_mouse_x, my = g_mouse_y; // the hand does not move while it clicks
                message = kMessages[b] + !down;
                wparam = flags;
                run_ours([&] { send_button(kButtons[b], flags, down, mx, my); });
                run_theirs([&] { guest::call(handle_message, {window, message, wparam, uint32_t(my) << 16 | uint32_t(mx)}); });
                message = 0;
                break;
            }
            case 15: case 16: case 17: {
                const uint32_t key = 0x20 + random() % 64;
                message = what == 17 ? 0x101u : 0x100u;
                wparam = key;
                run_ours([&] { send_key(key, what != 17); });
                break;
            }
            case 18: message = 0x102; wparam = 32 + random() % 200; run_ours([&] { send_character(wparam); }); break;
            default: {                            // the keys that go along with others
                constexpr uint32_t kKeys[] = {kShiftKey, kControlKey, kAltKey, kLeftWindowsKey, kRightWindowsKey};
                const uint32_t key = kKeys[random() % 5];
                post_key(key, 0, false, !key_down(key), false); // both ask for the state of the keyboard; the message itself is thrown away
                for (const Text m; guest::call(guest::find_export("user32", "PeekMessageA"), {m.at, 0, 0, 0, 1});) {}
                run_theirs([] { original<void()>(0x1000d340)(); });
                run_ours([] { check_windows_keys(); });
            }
            }
            if (message) run_theirs([&] { guest::call(handle_message, {window, message, wparam, uint32_t(y) << 16 | uint32_t(x)}); });
            const size_t n = std::min(theirs.size(), ours.size());
            for (size_t k = 0; k < std::max(theirs.size(), ours.size()); ++k)
                ASSERT_TRUE(k < n && theirs[k] == ours[k]) << step << "\n original: " << show(theirs, k) << "\n ours: " << show(ours, k);
            theirs.clear();
            ours.clear();
            ASSERT_EQ(old<int32_t>(0x10047d98), g_mouse_x) << step;
            ASSERT_EQ(old<int32_t>(0x10047d9c), g_mouse_y) << step;
            for (const auto& [p, q] : regions) {
                ASSERT_EQ(std::memcmp(&p->left, &q->left, 20), 0) << step;
                ASSERT_EQ(p->button, q->button) << step;
                ASSERT_EQ(p->button_before, q->button_before) << step;
                ASSERT_EQ(p->with_mouse, q->with_mouse) << step;
                ASSERT_EQ(p->knows_mouse, q->knows_mouse) << step;
                ASSERT_EQ(p->below ? p->below->owner : 0, q->below ? q->below->owner : 0) << step;
                const Region *const a = regions[0].first, *const b = regions[0].second;
                ASSERT_EQ(original<addr(const Region*, const Region*)>(0x10014b60)(a, p), compare_region(b, q)) << step;
            }
            Region* const top = original<Region*()>(0x10014bd0)();
            ASSERT_EQ(top ? top->owner : 0, last_region() ? last_region()->owner : 0) << step;
            if (top) { ASSERT_EQ(guest::to_guest(original<Region*(Region*)>(0x10014be0)(top)) != 0, previous_region(last_region()) != nullptr) << step; }
        }
    });
}
// With the city enlarged a region is found by more than its place. Each one that hears of the mouse must also hear when it is gone, or the map
// would scroll for ever.
TEST_F(Original, EnterAndLeaveAreBalancedWhenTheAnswerDependsOnThePlace) {
    play([] {
        std::vector<Heard> heard;
        std::mt19937 random(21), answers(22);
        g_heard = &heard;
        g_answers = &answers;
        const Text table;
        fill(table.as<InputHandlers>(), std::make_integer_sequence<int, 13>());
        set_input_handlers(&table.as<InputHandlers>());
        start_input();
        constexpr int kClick = 3, kEnter = 8, kLeave = 9;
        mouse_hooks.finds = [](const Region& r, int32_t x, int32_t y) { // even owners: panels
            return r.contains(x, y) && (!g_mouse_part || r.owner % 2 || g_mouse_part & MousePlace::kPanel);
        };
        std::vector<Region*> regions;
        std::map<addr, bool> has_mouse;
        const auto between = [&](int low, int high) { return low + int(random() % uint32_t(high - low + 1)); };
        for (int i = 0; i < 5000; ++i) {
            const int x = between(0, 220), y = between(0, 160);
            switch (between(0, 6)) {
            case 0: if (regions.size() < 9) { regions.push_back(create_region(addr(i + 1), between(-20, 200), between(-20, 150), between(0, 120), between(0, 100))); break; } [[fallthrough]];
            case 1: if (!regions.empty()) move_region(regions[random() % regions.size()], x, y, between(0, 150), between(0, 100)); break;
            case 2: tell_new_regions(); break;
            case 3: g_mouse_part = uint8_t(random() % 3); send_mouse_move(0, g_mouse_x, g_mouse_y); break; // the zoom changes, not the mouse
            case 4: send_button(kLeftButton, 0, random() % 2, g_mouse_x, g_mouse_y); break;
            default: g_mouse_part = uint8_t(random() % 3); send_mouse_move(0, x, y); break;
            }
            for (const Heard& h : heard) {
                if (h.handler == kEnter || h.handler == kLeave) { ASSERT_NE(std::exchange(has_mouse[h.event.owner], h.handler == kEnter), h.handler == kEnter) << i; }
                if (h.handler == kClick) { ASSERT_TRUE(!g_mouse_part || h.event.owner % 2 || g_mouse_part & MousePlace::kPanel) << i; }
            }
            heard.clear();
            tell_new_regions();
            for (const Heard& h : heard) if (h.handler == kEnter || h.handler == kLeave) has_mouse[h.event.owner] = h.handler == kEnter;
            heard.clear();
            for (const Region* const r : regions) ASSERT_EQ(has_mouse[r->owner], mouse_hooks.finds(*r, g_mouse_x, g_mouse_y)) << i;
        }
        mouse_hooks = {};
        g_mouse_part = 0;
    });
}
TEST(Events, TheSamePlaceOfThePictureCanBeAnotherPart) {
    Event e;
    while (next_event(e)) {}
    post_mouse_move(5, 6);
    post_mouse_move(5, 6);
    ASSERT_TRUE(next_event(e));
    EXPECT_EQ(e.place.part, 0);
    EXPECT_FALSE(next_event(e));
    post_mouse_move(5, 6, {MousePlace::kPanel, 70, 80});
    ASSERT_TRUE(next_event(e));
    EXPECT_EQ(e.place.part, MousePlace::kPanel);
    EXPECT_EQ(e.place.view_y, 80);
    post_mouse_button(Button::Left, true, 5, 6, {MousePlace::kCity, 7, 8});
    ASSERT_TRUE(next_event(e));
    EXPECT_EQ(e.place.part, MousePlace::kCity);
    EXPECT_EQ(e.flags, uint32_t(kWithLeft));
    post_mouse_button(Button::Left, false, 5, 6);
    ASSERT_TRUE(next_event(e));
    EXPECT_EQ(e.place.part, 0);
}
} // namespace hgn::platform::test
