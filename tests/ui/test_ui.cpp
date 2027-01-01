#include "compare/check.h"
// Interface classes: the user's own program (HGN_GAME_DIR) and our functions run on the same made-up screens, and the bridge compares
// everything that they change. Recorded missions hardly use menus, so most of the work is here. Members get random but valid values.
#include "base/bindings.h"
#include "base/random.h"
#include "compare/machine.h"
#include "runtime/sync.h"
#include "ui/bevel.h"
#include "ui/bindings.h"
#include "ui/body.h"
#include "ui/buttons.h"
#include "ui/cells.h"
#include "ui/complex_control.h"
#include "ui/edit_box.h"
#include "ui/effects.h"
#include "ui/fonts.h"
#include "ui/label.h"
#include "ui/media.h"
#include "ui/scroll_bar.h"
#include "ui/selector.h"
#include "ui/water.h"
#include "compare/win32/host.h"
#include <cstdlib>
#include <functional>
#include <gtest/gtest.h>
#include <map>
#include <random>
#include <set>
using namespace hgn;
using namespace hgn::ui;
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
        for (const port::Binding& b : ui::bindings()) t.emplace(b.name, &b);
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

XIIIGraphicNode* picture(int32_t w, int32_t h, const char* name = nullptr) {
    XIIIGraphicNode* const g = construct_graphic_node(kProgram, room<XIIIGraphicNode>());
    g->width = w;
    g->height = h;
    g->blit.left = pick(0, 1) * pick(-3, 3);
    g->blit.top = pick(0, 1) * pick(-3, 3);
    if (name) set_text(&g->name, name);
    return g;
}
XIIIGraphicNode* canvas(int32_t w, int32_t h) {    // one with pixels
    static base::platform::Color* const color = guest::ptr<base::platform::Color>(guest::to_guest(chars("rgb")));
    return the_engine()->graphics->add_filled(w, h, color, false, 0);
}

// A level with one cell on a screen without a graphics card: pictures have a size but no pixels.
struct Screen {
    XIIIEngine* engine = room<XIIIEngine>();
    XIIILevel* level;
    XIIICell* cell;
    XIIIFontNode* font;

    explicit Screen(uint32_t seed, XIIICell* (*make_cell)(XIIICell*) = nullptr, uint32_t cell_size = sizeof(XIIICell)) {
        g_random.seed(seed);
        construct_animator(kProgram, engine);
        engine->table = kProgram.at(kProgram.engine);
        engine->frames_per_pulse = 24;
        engine->frame = uint32_t(pick(0, 3));
        engine->pulse_duration = 1000;
        engine->screen_width = 800;
        engine->screen_height = 600;
        engine->animating = true;
        engine->bevel_width = pick(0, 3);
        engine->label_distance = 2 * engine->bevel_width;
        engine->bevel_style = 33;
        for (int i = 0; i < 8; ++i) engine->colors[i] = {uint8_t(i), uint8_t(2 * i), uint8_t(3 * i)};
        guest::ref<addr>(0x546b18) = guest::to_guest(engine);
        engine->mice.value = guest::to_guest(make<XIIIList, mouse::construct_list>());
        for (int i = 0; i < 2; ++i) engine->mice->append(make<MouseNode, mouse::construct>());
        engine->mouse.value = engine->mice->first.value;
        engine->retired.value = guest::to_guest(construct_xiii_list(kProgram, room<XIIIList>()));
        engine->graphics.value = guest::to_guest(construct_graphic_list(kProgram, room<XIIIGraphicList>()));

        font = make<XIIIFontNode, font::construct>();
        font->height = 12;
        font->space_width = 4;
        font->gap = 1;
        font->cell_width = 9;
        static XIIIGraphicNode* const* const letters = [] {
            static XIIIGraphicNode* all['z' + 1];
            for (int c = 'a'; c <= 'z'; ++c) all[c] = canvas(3 + c % 7, 12);
            return all;
        }();
        for (int c = 'a'; c <= 'z'; ++c) font->letters[c].value = guest::to_guest(letters[c]);
        engine->font.value = guest::to_guest(font);
        if (flip()) engine->system_font.value = engine->font.value;

        level = construct_level(kProgram, room<XIIILevel>());
        level->graphics.value = guest::to_guest(construct_graphic_list(kProgram, room<XIIIGraphicList>()));
        level->sounds.value = guest::to_guest(make<XIIISortedList, sound_list::construct>());
        level->movies.value = guest::to_guest(make<MovieList, movie_list::construct>());
        static_cast<MovieList*>(level->movies.get())->graphics = level->graphics;
        engine->append(level);
        engine->level.value = guest::to_guest(level);
        level->animating = true;

        cell = guest::ptr<XIIICell>(guest::alloc(cell_size));
        if (make_cell) make_cell(cell);
        else construct_cell(kProgram, cell);
        level->append(cell);
        cell->left = pick(0, 40);
        cell->top = pick(0, 40);
        cell->width = cell->virtual_width = 400;
        cell->height = cell->virtual_height = 300;
        cell->offset_x = pick(0, 1) * pick(0, 30);
        cell->offset_y = pick(0, 1) * pick(0, 30);
        cell->animating = flip();
    }
    ~Screen() { guest::ref<addr>(0x546b18) = 0; }

    XIIIMediaNode* sound(const char* name) const {
        auto* const s = make<XIIIMediaNode, sound::construct>();
        set_text(&s->name, name);
        level->sounds->append(s);
        return s;
    }
    Sequence* add_sequence(XIIISprite* s, int frames) const {
        auto* const q = make<Sequence, sequence::construct>();
        q->frames_per_pulse = uint32_t(1 << pick(0, 3));
        q->repeats = pick(-1, 3);
        for (int i = 0; i < frames; ++i) {
            auto* const f = make<Frame, frame::construct>();
            f->duration = uint32_t(pick(1, 3));
            f->left = pick(-5, 5);
            f->top = pick(-5, 5);
            if (pick(0, 5)) f->data = guest::to_guest(picture(pick(1, 60), pick(1, 40)));
            q->append(f);
        }
        if (!pick(0, 3)) q->data = guest::to_guest(sound("noise"));
        s->append(q);
        return q;
    }
    void scatter(XIIISprite* s) const {           // random state of a sprite
        const int n = pick(1, 3);
        for (int i = 0; i < n; ++i) add_sequence(s, pick(1, 3));
        s->sequence.value = pick(0, 5) ? guest::to_guest(s->at(pick(0, n - 1))) : 0;
        s->frame.value = s->sequence && pick(0, 5) ? guest::to_guest(s->sequence->at(pick(0, s->sequence->count - 1))) : 0;
        s->left = pick(-20, 380);
        s->top = pick(-20, 280);
        s->actual_left = s->left + pick(-2, 2);
        s->actual_top = s->top + pick(-2, 2);
        s->actual_width = pick(0, 60);
        s->actual_height = pick(0, 60);
        s->sequence_counter = pick(-1, 3);
        s->duration_counter = pick(1, 2);
        s->motion_x = pick(-3, 3);
        s->motion_y = pick(-3, 3);
        s->motion_duration = pick(-1, 2);
        s->motion_counter = pick(-1, 2);
        s->motion_delay = pick(0, 2);
        s->motion_delay_counter = pick(0, 1);
        s->moving = flip();
        s->animating = pick(0, 3) != 0;
        s->mouse_inside = flip();
        s->transparency_check = flip();
        s->invisible = flip();
        s->redraw = flip();
        s->default_input_result = flip();
        s->default_frames_per_pulse = uint32_t(pick(1, 12));
    }
    template <class T, T* (*Construct)(T*)> T* add(XIIIList* to = nullptr) const {
        T* const s = make<T, Construct>();
        scatter(s);
        (to ? to : cell)->append(s);
        return s;
    }
    XIIISprite* add_sprite(XIIIList* to = nullptr) const { return add<XIIISprite, sprite::construct>(to); }
    template <class T> void scatter_control(T* c) const {
        c->enabled = pick(0, 3) != 0;
        c->can_focus = flip();
        c->focused = c->enabled && c->can_focus && flip();
        c->changed = flip();
        c->shortcut_key = uint32_t(pick(0, 1) * 'a');
        c->shortcut_modifiers = uint32_t(pick(0, 1) * 4);
        c->drag_state = pick(0, 2);
        c->draggable = uint32_t(pick(0, 1));
        c->receives = uint32_t(pick(0, 1));
        c->receives_many = uint32_t(pick(0, 1));
        c->dialog_role = pick(0, 2);
        c->label_side = pick(0, 4);
        c->bevel_width = pick(0, 3);
        c->label_distance = 2 * c->bevel_width;
        if (flip()) c->hot_mouse.value = guest::to_guest(pick(0, 1) ? engine->mice->first.get() : engine->mice->last.get());
    }
    XIIIControl* add_control() const {
        auto* const c = add<XIIIControl, control::construct>();
        scatter_control(c);
        return c;
    }
    void add_paper(XIIIPage* p, int32_t w, int32_t h) const {
        p->text_font.value = guest::to_guest(font);
        p->paper.value = guest::to_guest(canvas(w, h));
        p->text_width = w;
        p->text_height = h;
    }
    Label* add_label(XIIIControl* to) const {
        auto* const l = add<Label, label::construct>();
        add_paper(l, 60, 12);
        if (pick(0, 4)) set_text(&l->caption, "some caption");
        body::attach(to->body.get(), l);
        to->label.value = guest::to_guest(l);
        to->refer_to(l);
        return l;
    }
    void add_button_parts(XIIIButton* b) const {
        const auto some = [&] { return pick(0, 3) ? guest::to_guest(b->at(pick(0, b->count - 1))) : 0u; };
        b->up.value = some();
        b->down.value = some();
        b->hilited.value = some();
        b->dimmed.value = some();
        if (flip()) b->click_sound.value = guest::to_guest(sound("click"));
        if (flip()) b->hilite_sound.value = guest::to_guest(sound("hilite"));
        b->click_delay = pick(0, 2);
        b->click_sound_plays = b->click_sound && !pick(0, 2);
        b->hilite_sound_played = flip();
        b->pressed = flip();
        b->with_sound = pick(0, 3) != 0;
    }
    template <class T, T* (*Construct)(T*)> T* add_button() const {
        T* const b = add<T, Construct>();
        scatter_control(b);
        add_button_parts(b);
        return b;
    }
    XIIIScrollBar* add_scroll_bar(XIIIComplexControl* to, bool horizontal) const {
        auto* const bar = add_button<XIIIScrollBar, scroll_bar::construct>();
        bar->horizontal = horizontal;
        ScrollButton* parts[3];
        for (int i = 0; i < 3; ++i) {
            parts[i] = add_button<ScrollButton, scroll_button::construct>();
            parts[i]->scroll_bar.value = guest::to_guest(bar);
            parts[i]->action = i == 2 ? 0 : 1 + i + 2 * !horizontal;
        }
        if (pick(0, 5)) bar->back_button.value = guest::to_guest(parts[0]);
        if (pick(0, 5)) bar->forward_button.value = guest::to_guest(parts[1]);
        if (pick(0, 9)) bar->thumb.value = guest::to_guest(parts[2]);
        bar->maximum = pick(0, 3) * pick(0, 50);
        bar->location = pick(0, bar->maximum);
        bar->step = pick(1, 5);
        bar->page_step = pick(1, 20);
        bar->scrolled.value = guest::to_guest(to);
        if (!pick(0, 2)) {
            auto* const home = add_button<HomeButton, home_button::construct>();
            add_check_parts(home);
            home->scroll_bar.value = guest::to_guest(bar);
            bar->home_button.value = guest::to_guest(home);
        }
        if (to) (horizontal ? to->horizontal_bar : to->vertical_bar).value = guest::to_guest(bar);
        return bar;
    }
    void add_check_parts(CheckButton* b) const {
        const auto some = [&] { return pick(0, 3) ? guest::to_guest(b->at(pick(0, b->count - 1))) : 0u; };
        for (auto* const p : {&b->off, &b->on}) {
            p->up.value = some();
            p->down.value = some();
            p->hilited.value = some();
            p->dimmed.value = some();
        }
        b->checked = flip();
    }
    static Input* input(XIIISprite* s) {
        auto* const i = room<Input>();
        constexpr uint32_t kKeys[] = {9, 13, 27, 'a', 93, 38, 40, 'b'}, kFlags[] = {0, 0, 0, 4, 8, 1, 2, 0x10};
        i->sprite.value = guest::to_guest(s);
        i->key = kKeys[pick(0, 7)];
        i->flags = kFlags[pick(0, 7)];
        i->x = pick(-10, 450);
        i->y = pick(-10, 350);
        return i;
    }
};

class Ui : public testing::Test {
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
        port::install(ui::bindings(), port::Mode::Check);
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
constexpr uint32_t kSeeds = 40;

// ---- sprites --------------------------------------------------------------------------------------------
TEST_F(Ui, SpritesOnTheirOwn) {
    play([] {
        for (uint32_t seed = 0; seed < kSeeds; ++seed) {
            const Screen screen(seed);
            const auto each = [&](std::initializer_list<const char*> names, auto... a) { for (const char* const name : names) run(std::string("XIIISprite::") + name, screen.add_sprite(), a...); };
            run<XIIISprite*>("XIIISprite::XIIISprite", room<XIIISprite>());
            each({"do_free", "do_clear", "do_move", "do_moved", "move", "moved", "start_motion", "stop_motion", "do_pause", "do_resume", "do_prevent", "do_force", "after_start", "do_stop", "do_animate_frame",
                "do_prepare_frame", "move_to_first", "move_to_last", "create_region", "destroy_region", "drop"});
            for (const char* const name : {"can_use_input", "can_select_frame", "can_start", "can_stop"}) run<bool>(std::string("XIIISprite::") + name, screen.add_sprite());
            for (const char* const name : {"key_down", "key_up", "key_press", "mouse_click", "mouse_double_click", "mouse_down", "mouse_up", "mouse_move", "mouse_enter", "mouse_leave", "joy_down", "joy_up", "joy_move",
                     "default_input_result"})
                run<bool>(std::string("XIIISprite::") + name, screen.add_sprite(), Screen::input(nullptr));
            XIIISprite* const s = screen.add_sprite();
            if (s->sequence) {
                run("XIIISprite::do_next_frame", s);
                run("XIIISprite::do_start", s);
            }
            for (const bool on : {true, false, flip()}) {
                for (const char* const name : {"set_transparency_check", "set_uses_keyboard", "set_uses_mouse", "set_uses_joystick", "set_modal", "set_invisible", "set_default_input_result", "rewind"})
                    run(std::string("XIIISprite::") + name, s, on);
                run<bool>("XIIISprite::set_uses_input", s, on);
                run<bool>("XIIISprite::set_dragging", s, on);
            }
            for (int i = 0; i < 4; ++i) {
                run("XIIISprite::set_location", s, pick(-50, 400), pick(-50, 400));
                const int32_t x = s->actual_left + pick(-10, 60), y = s->actual_top + pick(-10, 60);
                s->transparency_check = flip();
                run<bool>("XIIISprite::is_transparent", s, x, y);
                run<bool>("XIIISprite::find_mouse", s, x, y);
                for (const char* const name : {"x_on_screen", "y_on_screen", "x_in_cell", "y_in_cell"}) run<int32_t>(std::string("XIIISprite::") + name, s, pick(-50, 400));
            }
            run("XIIISprite::set_actual_bounds", s, pick(0, 9), pick(0, 9), pick(0, 9), pick(0, 9));
            run("XIIISprite::set_motion", s, pick(-3, 3), pick(-3, 3));
            for (const char* const name : {"set_motion_duration", "set_motion_delay", "set_default_frames_per_pulse"}) for (const int32_t v : {0, 7}) run(std::string("XIIISprite::") + name, s, v);
            run("XIIISprite::set_counters", s, pick(-3, 3), pick(0, 9));
            for (Sequence* const q : {static_cast<Sequence*>(s->first.get()), static_cast<Sequence*>(s->last.get()), static_cast<Sequence*>(nullptr), static_cast<Sequence*>(s->last.get())}) {
                run<Sequence*>("XIIISprite::select_sequence", s, q);
                run<Frame*>("XIIISprite::select_frame", s, q ? q->first_frame() : nullptr);
                run("XIIISprite::do_detach", s, q);
                run("XIIISprite::do_attach", s, q);
            }
            for (const int32_t frames : {0, 5}) run<Sequence*>("XIIISprite::add_sequence", s, frames, pick(-2, 2));
            run<addr>("XIIISprite::create_node", s);
            run("XIIISprite::set_receiver", s, screen.add_sprite());
            run<XIIISprite*>("XIIISprite::find_receiver", s);
            for (XIIIObject* const object : {static_cast<XIIIObject*>(s->receiver.get()), static_cast<XIIIObject*>(s->body.get())}) run("XIIISprite::do_abort_reference_to", s, object);
        }
    });
}
TEST_F(Ui, SpritesWithABody) {
    play([] {
        for (uint32_t seed = 0; seed < kSeeds; ++seed) {
            const Screen screen(seed);
            const auto family = [&] {
                XIIISprite* const s = screen.add_sprite();
                for (int i = pick(1, 3); i--;) {
                    XIIISprite* const part = screen.add_sprite();
                    run<XIIINode*>("Body::attach", s->body.get(), part);
                    if (flip()) body::attach(part->body.get(), screen.add_sprite());
                }
                screen.add_sprite();
                return s;
            };
            for (const char* const name : {"move_to_first", "move_to_last", "do_pause", "do_resume", "do_prevent", "do_force", "after_start", "do_stop", "do_clear"}) run(std::string("XIIISprite::") + name, family());
            for (const char* const name : {"move_before", "move_after"}) for (int i = 0; i < 3; ++i) run<XIIINode*>(std::string("XIIISprite::") + name, family(), screen.cell->at(pick(0, screen.cell->count - 1)));
            XIIISprite* const s = family();
            for (int i = 0; i < 3; ++i) run("XIIISprite::set_location", s, pick(0, 300), pick(0, 300));
            auto* const b = room<control::Bounds>();
            for (const bool with_body : {false, true})
                for (const bool all : {false, true}) {
                    *b = {pick(0, 50), pick(0, 50), pick(0, 1) * pick(0, 50), pick(0, 50)};
                    run("XIIISprite::get_maximum_bounds", s, &b->left, &b->top, &b->width, &b->height, with_body, all);
                }
            run("XIIISprite::get_maximum_size", s, &b->width, &b->height);
            run<bool>("XIIISprite::send_message", screen.add_sprite(), 3, static_cast<XIIINode*>(nullptr));
            run("XIIISprite::change_cell", s, static_cast<XIIICell*>(nullptr));
            XIIICell* const other = construct_cell(kProgram, room<XIIICell>());
            screen.level->append(other);
            other->left = 100;
            other->offset_y = 7;
            run("XIIISprite::change_cell", s, other);

            XIIISprite* const part = guest::ptr<XIIISprite>(s->body->first->data);
            run<XIIINode*>("Body::attach", s->body.get(), part);
            run<XIIINode*>("Body::attach", s->body.get(), static_cast<XIIISprite*>(nullptr));
            run<XIIINode*>("Body::attach", s->body.get(), s);
            run("Body::detach", s->body.get(), part);
            run("Body::detach", s->body.get(), part);
            run("Body::detach", s->body.get(), static_cast<XIIISprite*>(nullptr));
            run<addr>("Body::create_node", s->body.get());
            run("Body::do_abort_reference_to", s->body.get(), s->body->first ? guest::ptr<XIIISprite>(s->body->first->data) : part);
            run("Body::do_clear", family()->body.get());
            run<Body*>("Body::Body", room<Body>());
            for (const char* const name : {"Part::Part", "Member::Member"}) run<XIIINode*>(name, room<XIIINode>());
            auto* const organization = run<XIIIList*>("Organization::Organization", room<XIIIList>());
            run<addr>("Organization::create_node", organization);
            for (XIIIObject* const object : {static_cast<XIIIObject*>(s), static_cast<XIIIObject*>(s), static_cast<XIIIObject*>(nullptr), static_cast<XIIIObject*>(part)}) run<XIIINode*>("Organization::add", organization, object);
            run<addr>("Member::set_data", organization->first.get(), 5u);
            run<addr>("Member::set_data", make<XIIINode, organization::construct_member>(), guest::to_guest(construct_xiii_object(kProgram, room<XIIIObject>())));
            run("Organization::do_clear", organization);
        }
    });
}
TEST_F(Ui, Dragging) {
    play([] {
        for (uint32_t seed = 0; seed < kSeeds; ++seed) {
            const Screen screen(seed);
            for (const bool wanted : {false, true}) {
                XIIISprite* const s = screen.add_sprite();
                screen.add_sprite();
                if (wanted) s->receiver.value = guest::to_guest(screen.add_sprite());
                run("XIIISprite::drag", s, pick(0, 300), pick(0, 300));
                run("XIIISprite::do_prepare_frame", s);
                run("XIIISprite::drop", s);
                XIIIControl* const c = screen.add_control();
                run<bool>("XIIIControl::set_dragging", c, true);
                run<bool>("XIIIControl::skip_dragging_request", c);
                run("XIIIControl::set_draggable", c, wanted);
                run("XIIIControl::set_draggable", screen.add_control(), wanted);
                run<bool>("XIIIControl::set_dragging", c, false);
                run("XIIIControl::set_receives", c, wanted);
                run<bool>("XIIIControl::can_receive", c, s);
                run("XIIIControl::do_receive", c, s);
                for (XIIIControl* const moved : {screen.add_control(), screen.add_control()}) {
                    call(moved, XIIISprite::kSetInput, true);
                    run<XIIISprite*>("XIIIControl::find_receiver", moved);
                }
                run("XIIIControl::fix", c);
            }
            XIIISprite* const s = screen.add_sprite();
            run("XIIISprite::do_drag", s);
            run("XIIISprite::do_abort_drop", s);
            run("XIIISprite::do_drag", s);
            run("XIIISprite::do_drop", s, screen.add_sprite());
        }
    });
}
TEST_F(Ui, SequencesAndFrames) {
    play([] {
        for (uint32_t seed = 0; seed < kSeeds; ++seed) {
            const Screen screen(seed);
            run<Sequence*>("Sequence::Sequence", room<Sequence>());
            run<Sequence*>("Sequence::create");
            run<Frame*>("Frame::Frame", room<Frame>());
            run<Frame*>("Frame::create");
            XIIISprite* const s = screen.add_sprite();
            auto* const q = static_cast<Sequence*>(s->last.get());
            auto* const b = room<control::Bounds>();
            *b = {pick(0, 50), pick(0, 50), pick(0, 1) * pick(0, 50), pick(0, 50)};
            run("Sequence::get_maximum_bounds", q, &b->left, &b->top, &b->width, &b->height);
            run("Sequence::get_maximum_size", q, &b->width, &b->height);
            run("Sequence::dump_fields", q);
            for (const int32_t v : {0, -4, 7}) {
                run("Sequence::set_frames_per_pulse", q, v);
                run("Sequence::set_repeats", q, v);
                run("Frame::set_duration", q->first_frame(), v);
            }
            run("Frame::set_location", q->first_frame(), 3, 4);
            run<addr>("Sequence::create_node", q);
            XIIIMediaNode* const sound = screen.sound("other");
            for (XIIIMediaNode* const m : {sound, static_cast<XIIIMediaNode*>(nullptr), sound}) run<addr>("Sequence::set_data", q, m);
            run("Sequence::do_abort_reference_to", q, sound);
            run("Sequence::do_abort_reference_to", q, sound);
            XIIIGraphicNode* const graphics[] = {picture(10, 10, "named"), nullptr, picture(20, 20)};
            Frame* const f = q->first_frame();
            for (XIIIGraphicNode* const g : graphics) run<addr>("Frame::set_data", f, g);
            run("Frame::do_abort_reference_to", f, graphics[2]);
            run("Frame::do_abort_reference_to", f, graphics[2]);
            for (XIIIGraphicNode* const g : {picture(5, 5), picture(5, 5, "named"), static_cast<XIIIGraphicNode*>(nullptr)}) {
                auto* const other = make<Frame, frame::construct>();
                frame::set_data(other, g);
                run("Frame::do_free", other);
            }
            run<Frame*>("Sequence::add_graphic", q, picture(5, 6), 1, 2, 3u);
            run<Frame*>("Sequence::add_graphic", q, static_cast<XIIIGraphicNode*>(nullptr), 1, 2, 3u);
            XIIIGraphicList* const without = q->graphics.get();
            q->graphics.value = 0;
            run<Frame*>("Sequence::add_filled", q, 4, 5, chars("rgb"), 2u);
            run<Frame*>("Sequence::add_black", q, 4, 5);
            run<Frame*>("Sequence::add_file", q, chars("none"), 2u);
            run<Frame*>("Sequence::add_file_at", q, chars("none"), 1, 2, 3u, false);
            q->graphics.value = guest::to_guest(without);
            run<Frame*>("Sequence::add_empty", q, 0, 0, 2u);
            run("Sequence::do_clear", q);
        }
    });
}
TEST_F(Ui, SpritesInFiles) {
    play([] {
        for (uint32_t seed = 0; seed < kSeeds; ++seed) {
            const Screen screen(seed);
            XIIIMemoryStream* const stream = construct_memory_stream(room<XIIIMemoryStream>());
            stream->owns = true;
            stream->size = 65536;
            static_cast<XIIIStream*>(stream)->open(8, 0);
            XIIISprite* const s = screen.add_sprite();
            const auto both = [&](const std::string& save, const std::string& load, auto* object) {
                stream->position = 0;
                run<bool>(save, object, stream);
                stream->position = 0;
                run<bool>(load, object, stream);
            };
            for (const char* const part : {"sequence", "frame", "input", "body", "movie"}) both(std::string("XIIISprite::save_") + part, std::string("XIIISprite::load_") + part, s);
            s->sequence.value = 0;
            both("XIIISprite::save_frame", "XIIISprite::load_frame", s);
            s->frame.value = 0;
            both("XIIISprite::save_frame", "XIIISprite::load_frame", s);
            body::attach(s->body.get(), screen.add_sprite());
            both("XIIISprite::save_body", "XIIISprite::load_body", s);
            auto* const q = static_cast<Sequence*>(s->first.get());
            both("Sequence::save_sound", "Sequence::load_sound", q);
            both("Sequence::save_sound", "Sequence::load_sound", make<Sequence, sequence::construct>());
            both("Frame::save_data", "Frame::load_graphic", make<Frame, frame::construct>());
            XIIIMediaNode* const sound = make<XIIIMediaNode, sound::construct>();
            both("MediaNode::save_state", "SoundNode::load_state", sound);
            auto* const movie = make<MovieNode, movie::construct>();
            both("MediaNode::save_state", "MovieNode::load_state", movie);
            for (const uint8_t bytes : {uint8_t(1), uint8_t(0)}) {
                stream->position = 0;
                stream->write_byte(1);
                stream->write_byte(bytes);
                stream->position = 0;
                run<bool>("SoundNode::load_state", sound, stream);
                stream->position = 0;
                run<bool>("MovieNode::load_state", movie, stream);
            }
            stream->position = stream->size;      // nothing left to read, no room to write
            for (const char* const part : {"sequence", "frame", "input", "body", "movie"}) for (const char* const way : {"save_", "load_"}) run<bool>(std::string("XIIISprite::") + way + part, s, stream);
        }
    });
}

// ---- controls -------------------------------------------------------------------------------------------
TEST_F(Ui, Controls) {
    play([] {
        for (uint32_t seed = 0; seed < 2 * kSeeds; ++seed) {
            const Screen screen(seed);
            for (int i = 0; i < 3; ++i) screen.add_control();
            const auto each = [&](std::initializer_list<const char*> names, auto... a) { for (const char* const name : names) run(std::string("XIIIControl::") + name, screen.add_control(), a...); };
            run<XIIIControl*>("XIIIControl::XIIIControl", room<XIIIControl>());
            each({"enable", "disable", "focus", "execute", "pop_up", "do_pop_up", "change", "accept", "reject", "after_execute", "complete", "do_complete", "do_enable_body_parts", "do_disable_body_parts", "do_prevent", "do_clear",
                "do_free", "show_caption", "set_usual_bevel", "set_no_bevel", "dump_fields"});
            for (const char* const name : {"enter", "leave", "can_leave"}) for (XIIIControl* const other : {screen.add_control(), static_cast<XIIIControl*>(nullptr)}) run<bool>(std::string("XIIIControl::") + name, screen.add_control(), other);
            run<bool>("XIIIControl::is_enabled", screen.add_control());
            for (const char* const name : {"key_down", "key_up", "do_key_down", "do_mouse_click", "do_mouse_double_click", "do_mouse_down", "do_mouse_up", "do_mouse_move", "do_mouse_leave"})
                for (int i = 0; i < 4; ++i) run<bool>(std::string("XIIIControl::") + name, screen.add_control(), Screen::input(nullptr));
            XIIIControl* const c = screen.add_control();
            for (const bool on : {true, false}) {
                for (const char* const name : {"set_focusable", "set_changed"}) run(std::string("XIIIControl::") + name, c, on);
                run<bool>("XIIIControl::on_validate", c, on);
            }
            for (const int32_t v : {-1, 0, 5}) {
                for (const char* const name : {"set_dialog_role", "set_label_side", "set_bevel_style", "set_bevel_sides", "set_side_of_cell", "set_thickness"}) run(std::string("XIIIControl::") + name, c, v);
                for (const char* const name : {"set_size", "set_bevel_width"}) run<int32_t>(std::string("XIIIControl::") + name, c, v);
            }
            run("XIIIControl::set_shortcut", c, 5u, 4u);
            for (XIIINode* const mouse : {screen.engine->mice->last.get(), static_cast<XIIINode*>(nullptr)}) run<XIIINode*>("XIIIControl::set_hot_mouse", c, mouse);
            auto* const item = room<XIIIItem>();
            construct_xiii_list(kProgram, item);
            for (const bool popup : {false, true}) {
                item->is_popup = popup;
                run<XIIIObject*>("XIIIControl::set_popup", c, item);
            }
            run<XIIIObject*>("XIIIControl::set_popup", c, static_cast<XIIIItem*>(nullptr));
            XIIISprite* const bevel = screen.add<Bevel, bevel::construct>();
            run<XIIISprite*>("XIIIControl::set_bevel", c, bevel);
            for (int i = 0; i < 2; ++i) run<XIIIObject*>("XIIIControl::register_object", c, bevel);
            for (XIIIObject* const object : {static_cast<XIIIObject*>(bevel), static_cast<XIIIObject*>(bevel), static_cast<XIIIObject*>(c->hot_mouse.get())}) run("XIIIControl::do_abort_reference_to", c, object);
            body::attach(c->body.get(), screen.add_control());
            for (const char* const name : {"do_enable_body_parts", "do_disable_body_parts"}) run(std::string("XIIIControl::") + name, c);
            for (const char* const name : {"create_label", "create_bevel"}) run<addr>(std::string("XIIIControl::") + name, c);
        }
    });
}
TEST_F(Ui, Labels) {
    play([] {
        for (uint32_t seed = 0; seed < 2 * kSeeds; ++seed) {
            const Screen screen(seed);
            XIIIControl* const c = screen.add_control();
            run<Label*>("Label::Label", room<Label>());
            Label* const l = screen.add_label(c);
            for (const char* const text : {"new", "", static_cast<const char*>(nullptr), "caption"}) {
                run<addr>("Label::set_caption", l, chars(text));
                run<addr>("XIIIControl::set_caption", c, chars(text));
                for (const char* const name : {"do_show_activated", "show_activated", "do_show_hilited", "show_hilited", "do_show_dimmed", "show_dimmed"}) run(std::string("Label::") + name, l);
            }
            for (int i = 0; i < 3; ++i) {
                c->focused = flip();
                c->enabled = flip();
                run("XIIIControl::show_caption", c);
                l->mouse_inside = flip();
                run<bool>("Label::do_mouse_down", l, Screen::input(l));
            }
            auto* const b = room<control::Bounds>();
            XIIIComplexControl* const owner = construct_complex_control(kProgram, room<XIIIComplexControl>());
            screen.scatter(owner);
            screen.cell->append(owner);
            XIIIScrollBar* const bars[] = {screen.add_scroll_bar(owner, true), screen.add_scroll_bar(owner, false)};
            for (int i = 0; i < 10; ++i) {
                XIIISprite* const parts[] = {l, bars[0], bars[1], screen.add_control()};
                XIIISprite* const part = parts[pick(0, 3)];
                *b = {0, 0, pick(0, 1) * pick(0, 50), pick(0, 1) * pick(0, 50)};
                c->label_side = pick(0, 4);
                run<bool>("XIIIControl::calculate_bounds", c, part, &b->left, &b->top, &b->width, &b->height, pick(0, 50), pick(0, 50), pick(0, 50), pick(0, 50));
                run<bool>("Label::calculate_bounds", l, part, &b->left, &b->top, &b->width, &b->height, pick(0, 50), pick(0, 50), pick(0, 50), pick(0, 50));
                run<bool>("XIIIControl::find_place_of", c, part, &b->left, &b->top, &b->width, &b->height, flip(), flip());
                auto* const own = room<control::Bounds>();
                run<bool>("XIIIControl::find_place", c, part, &b->left, &b->top, &b->width, &b->height, &own->left, &own->top, &own->width, &own->height, flip(), flip());
                run<XIIIObject*>("XIIIControl::place_part", c, screen.add_control());
            }
            for (Label* const other : {l, static_cast<Label*>(nullptr), l}) run<XIIISprite*>("XIIIControl::set_label", c, other);
            XIIIControl* const plain = screen.add_control();
            run<XIIISprite*>("XIIIControl::set_label", plain, screen.add_label(screen.add_control()));
            screen.engine->font.value = 0;            // without a font there are no labels
            run<XIIISprite*>("XIIIControl::add_label", screen.add_control(), 1, 2, 30, 2);
            run<XIIISprite*>("XIIIControl::attach_label_at", screen.add_control(), 1, 2, 30, chars("abc"));
            run<XIIISprite*>("XIIIControl::attach_label_of_width", screen.add_control(), 30, chars("abc"));
            run<XIIISprite*>("XIIIControl::attach_label", screen.add_control(), chars("abc"));
            run("Label::~Label", make<Label, label::construct>());
        }
    });
}
TEST_F(Ui, ComplexControls) {
    play([] {
        for (uint32_t seed = 0; seed < kSeeds; ++seed) {
            const Screen screen(seed);
            const auto add = [&] {
                XIIIComplexControl* const c = construct_complex_control(kProgram, room<XIIIComplexControl>());
                screen.scatter(c);
                screen.scatter_control(c);
                screen.cell->append(c);
                return c;
            };
            XIIIComplexControl *const c = add(), *const other = add();
            const std::string prefix = "XIIIComplexControl::";
            for (const char* const name : {"new_horizontal_bar", "new_vertical_bar", "new_refresh_button"}) run<addr>(prefix + name, c);
            for (const bool horizontal : {true, false}) {
                XIIIScrollBar* const bar = screen.add_scroll_bar(nullptr, horizontal);
                for (XIIIScrollBar* const b : {bar, static_cast<XIIIScrollBar*>(nullptr), bar}) run<XIIIScrollBar*>(prefix + (horizontal ? "set_horizontal_bar" : "set_vertical_bar"), c, b);
                run<XIIIScrollBar*>(prefix + (horizontal ? "create_horizontal_bar" : "create_vertical_bar"), c); // it has one
            }
            auto* const refresh = screen.add_button<XIIIButton, refresh_button::construct>();
            for (XIIIButton* const b : {refresh, static_cast<XIIIButton*>(nullptr), refresh}) run<XIIIButton*>(prefix + "set_refresh_button", c, b);
            run<XIIIButton*>(prefix + "create_refresh_button", c, 1, 2);
            run<XIIIButton*>(prefix + "place_refresh_button", other);
            run("RefreshButton::do_execute", refresh);
            for (const char* const name : {"do_complete", "refresh", "scroll_in_view", "cascade"}) run(prefix + name, c);
            run(prefix + "scroll_horizontal", c, 5);
            run(prefix + "scroll_vertical", c, 6);
            for (XIIIComplexControl* const receiver : {other, static_cast<XIIIComplexControl*>(nullptr), other}) run<XIIIComplexControl*>(prefix + "set_cascade_receiver", c, receiver, flip());
            run(prefix + "cascade", c);
        }
    });
}

// ---- buttons --------------------------------------------------------------------------------------------
TEST_F(Ui, Buttons) {
    play([] {
        for (uint32_t seed = 0; seed < kSeeds; ++seed) {
            const Screen screen(seed);
            const auto add = [&] {
                auto* const b = screen.add_button<XIIIButton, button::construct>();
                if (flip()) screen.add_label(b);
                return b;
            };
            const std::string prefix = "XIIIButton::";
            run<XIIIButton*>(prefix + "XIIIButton", room<XIIIButton>());
            for (const char* const name : {"do_select_frame", "do_force", "show_state_now", "do_disable", "before_execute", "after_execute", "do_clear"}) run(prefix + name, add());
            run<bool>(prefix + "do_validate", add());
            for (const char* const name : {"do_key_down", "do_mouse_click", "do_mouse_double_click", "do_mouse_down", "do_mouse_up", "do_mouse_move", "do_mouse_leave"})
                for (int i = 0; i < 3; ++i) run<bool>(prefix + name, add(), Screen::input(nullptr));
            XIIIButton* const b = add();
            for (int i = 0; i < 5; ++i) {
                b->pressed = !pick(0, 3);
                b->enabled = pick(0, 4) != 0;
                run(prefix + "show_state", b, sprite::x_on_screen(b, b->actual_left) + pick(-5, 40), sprite::y_on_screen(b, b->actual_top) + pick(-5, 40));
            }
            for (const bool on : {true, false}) run(prefix + "set_pressed", b, on);
            for (XIIIMediaNode* const sound : {b->hilite_sound.get(), b->click_sound.get()}) run(prefix + "do_stop_sound", b, sound);
            for (const char* const name : {"set_up_picture", "set_hilited", "set_dimmed", "set_down"}) for (XIIINode* const q : {b->first.get(), static_cast<XIIINode*>(nullptr), b->last.get()}) run<addr>(prefix + name, b, q);
            run<addr>(prefix + "set_hilite_sound", b, screen.sound("new"));
            for (XIIINode* const object : {b->last.get(), static_cast<XIIINode*>(b->hilite_sound.get()), b->first.get()}) run(prefix + "do_abort_reference_to", b, object);
            sprite::do_drag(b);
            run(prefix + "do_abort_drop", b);
            sprite::do_drag(b);
            run(prefix + "do_drop", b, screen.add_sprite());

            // Without files of pictures.
            auto* const step = room<int32_t>();
            const char* const none = nullptr;
            run(prefix + "begin", add(), step);
            run(prefix + "add_up", add(), none);
            run(prefix + "add_states", add(), none, none, none);
            run(prefix + "add_sounds", add(), none, none);
            run(prefix + "finish", add(), step, 10, 20, flip());
            run(prefix + "set_up", add(), 10, 20, flip(), none, none, none, none, none, none);
            run(prefix + "set_up_empty", add(), 10, 20, 0, 30, flip(), none, none, none, none, none);

            run<XIIIButton*>("LoaderButton::LoaderButton", room<XIIIButton>());
            run("LoaderButton::do_execute", screen.add_button<XIIIButton, loader_button::construct>());
            run<XIIIButton*>("RefreshButton::RefreshButton", room<XIIIButton>());
            run("RefreshButton::set_up", add(), 1, 2);
            run("RefreshButton::do_execute", add());

            const auto add_check = [&] {
                auto* const check = screen.add_button<CheckButton, check_button::construct>();
                screen.add_check_parts(check);
                return check;
            };
            run<CheckButton*>("CheckButton::CheckButton", room<CheckButton>());
            for (const char* const name : {"do_execute", "check", "uncheck", "do_clear"}) run(std::string("CheckButton::") + name, add_check());
            for (const bool on : {true, false}) run<bool>("CheckButton::set_checked", add_check(), on);
            run("CheckButton::set_up", add_check(), 10, 20, flip(), flip(), none, none, none, none, none, none, none, none, none, none);
        }
    });
}
TEST_F(Ui, ScrollBars) {
    play([] {
        for (uint32_t seed = 0; seed < kSeeds; ++seed) {
            const Screen screen(seed);
            XIIIComplexControl* const c = construct_complex_control(kProgram, room<XIIIComplexControl>());
            screen.scatter(c);
            screen.scatter_control(c);
            screen.cell->append(c);
            const std::string prefix = "XIIIScrollBar::";
            run<XIIIScrollBar*>(prefix + "XIIIScrollBar", room<XIIIScrollBar>());
            for (const bool horizontal : {true, false}) {
                XIIIScrollBar* const bar = screen.add_scroll_bar(flip() ? c : nullptr, horizontal);
                for (const char* const name : {"do_enable", "do_disable", "do_step_forward", "step_forward", "do_step_back", "step_back", "follow_thumb", "thumb_moved", "show_location"}) run(prefix + name, bar);
                for (int i = 0; i < 4; ++i) {
                    bar->maximum = pick(0, 2) * pick(0, 100);
                    bar->enabled = pick(0, 4) != 0;
                    run(prefix + "show_location", bar);
                    if (bar->thumb) bar->thumb->set_location(bar->left + pick(-20, 60), bar->top + pick(-20, 60));
                    run<int32_t>(prefix + "location_of_thumb", bar);
                    run<bool>(prefix + "scroll_to_mouse", bar, pick(0, 400), pick(0, 400));
                    run(prefix + "follow_thumb", bar);
                    run<int32_t>(prefix + "set_location", bar, pick(-10, 120));
                    run<int32_t>(prefix + "do_set_location", bar, pick(-10, 120));
                    for (const char* const name : {"do_mouse_down", "do_mouse_up", "do_mouse_leave"}) run<bool>(prefix + name, bar, Screen::input(bar));
                }
                run(prefix + "do_move", bar);
                for (const int32_t v : {-1, 0, 7, 40}) for (const char* const name : {"set_maximum", "set_step", "set_page_step"}) run<int32_t>(prefix + name, bar, v);
                run<bool>(prefix + "can_receive", bar, bar->thumb.get());
                run<bool>(prefix + "can_receive", bar, c);
                for (const char* const name : {"create_home_button", "create_button"}) run<addr>(prefix + name, bar);
                auto* const place = room<Point>();
                run<bool>(prefix + "get_home_place", bar, &place->x, &place->y);

                if (HomeButton* const home = static_cast<HomeButton*>(bar->home_button.get())) {
                    for (const char* const name : {"do_check", "do_uncheck", "do_populate"}) run(std::string("HomeButton::") + name, home);
                    if (bar->scrolled) run<bool>("HomeButton::do_mouse_down", home, Screen::input(home));
                    for (HomeButton* const h : {static_cast<HomeButton*>(nullptr), home}) run<HomeButton*>(prefix + "set_home_button", bar, h);
                    run("HomeButton::do_abort_reference_to", home, bar);
                }
                run<HomeButton*>("HomeButton::HomeButton", room<HomeButton>());
                for (XIIIButton* const part : {bar->back_button.get(), bar->forward_button.get(), bar->thumb.get()}) {
                    if (!part) continue;
                    auto* const b = static_cast<ScrollButton*>(part);
                    for (int i = 0; i < 2; ++i) for (const char* const name : {"do_mouse_down", "do_mouse_up", "do_mouse_leave"}) run<bool>(std::string("ScrollButton::") + name, b, Screen::input(b));
                    run("ScrollButton::do_move", b);
                    run("ScrollButton::do_dragging", b, 1, 2);
                    run("ScrollButton::after_drop", b);
                    for (const int32_t action : {0, b->action}) run<int32_t>("ScrollButton::set_action", b, action);
                    run("ScrollButton::set_scroll_bar", b, bar);
                }
                run<ScrollButton*>("ScrollButton::ScrollButton", room<ScrollButton>());
                if (bar->thumb) run("ScrollButton::do_abort_reference_to", static_cast<ScrollButton*>(bar->thumb.get()), bar);

                ScrollButton* parts[3];
                for (ScrollButton*& p : parts) p = screen.add_button<ScrollButton, scroll_button::construct>();
                auto* const fresh = screen.add_button<XIIIScrollBar, scroll_bar::construct>();
                for (const int32_t size : {0, 10}) {   // too small
                    run(prefix + "set_up_plain", fresh, 1, 2, size, 100, 2, 10, horizontal, parts[0], parts[1], parts[2], true);
                    run(prefix + "set_up_colored", fresh, 1, 2, size, 100, 2, 10, horizontal, chars("rgb"), parts[0], parts[1], parts[2], true);
                }
                run(prefix + "set_up_colored", fresh, 1, 2, 300, 100, 2, 10, horizontal, chars("rgb"), parts[0], parts[1], static_cast<ScrollButton*>(nullptr), true);
                const char* const none = nullptr;
                run(prefix + "set_up", screen.add_button<XIIIScrollBar, scroll_bar::construct>(), 1, 2, 300, 100, 2, 10, horizontal, parts[0], parts[1], parts[2], flip(), none, none, none, none, none, none);
                run(prefix + "set_up_usual", fresh, 1, 2, 300, 100, 2, 10, horizontal, chars("rgb"));
                run(prefix + "set_horizontal", fresh, horizontal);
                for (XIIIObject* const object : {static_cast<XIIIObject*>(bar->back_button.get()), static_cast<XIIIObject*>(bar->thumb.get()), static_cast<XIIIObject*>(c)}) run(prefix + "do_abort_reference_to", bar, object);
            }
        }
    });
}

// ---- writing --------------------------------------------------------------------------------------------
TEST_F(Ui, Fonts) {
    play([] {
        const Screen screen(1);
        run<XIIIFontNode*>("Font::Font", room<XIIIFontNode>());
        XIIIList* const list = run<XIIIList*>("FontList::FontList", room<XIIIList>());
        run<addr>("FontList::create_node", list);
        auto* const f = run<XIIIFontNode*>("FontList::add", list, chars("name"), 10, 4, 1, 8);
        for (const char* const name : {"set_height", "set_space_width", "set_gap", "set_cell_width"}) for (const int32_t v : {-1, 0, 5}) run<int32_t>(std::string("Font::") + name, f, v);
        for (const char* const name : {"set_ink", "set_paper", "set_unused_color"}) run(std::string("Font::") + name, f, chars("rgb"));
        const auto c = [](char x) { const char text[] = {x, char(x + 1), char(x + 2), 0}; return chars(text); };
        run("Font::set_colors", f, c('a'), c('b'), c('c'), c('d'), c('e'), c('f'), c('g'), c('h'), c('i'), c('j'), c('k'), c('l'), c('m'), c('n'));
        run("Font::set_letter", f, uint32_t('x'), canvas(4, 5));
        XIIIFontNode* const nameless = make<XIIIFontNode, font::construct>();
        run("Font::load", nameless, 1, 2, uint32_t('a'), uint32_t('c'));
        run("Font::load_at", nameless, 2, uint32_t('a'), uint32_t('c'));
        run("Font::load_plain", nameless, uint32_t('a'), uint32_t(0));
        XIIIGraphicNode* const paper = canvas(100, 20);
        for (const char* const text : {"", "abc", "two words", "A b\tc", static_cast<const char*>(nullptr)})
            for (const bool proportional : {false, true}) {
                run<int32_t>("Font::text_width", screen.font, chars(text), proportional);
                for (const int32_t marked : {-1, 1}) run<int32_t>("Font::draw_text", screen.font, chars(text), paper, 5, pick(0, 15), proportional, marked);
            }
        run<int32_t>("Font::draw_text", screen.font, chars("abc"), static_cast<XIIIGraphicNode*>(nullptr), 5, 5, true, 0);
    });
}
EditBox* add_edit_box(const Screen& screen, const char* text) {
    auto* const e = screen.add<EditBox, edit_box::construct>();
    screen.scatter_control(e);
    screen.add_paper(e, 90, pick(1, 4) * 12);
    e->text_height = e->paper->height * pick(1, 2);
    if (pick(0, 4)) e->cursor.value = guest::to_guest(canvas(1, 12));
    e->can_focus = e->enabled = e->focused = pick(0, 4) != 0;
    e->proportional = flip();
    e->wrap = flip();
    e->tabulators = flip();
    e->lines = flip();
    e->spaces = flip();
    e->uses_keys = pick(0, 4) != 0;
    e->editable = pick(0, 4) != 0;
    e->cursor_hidden = flip();
    e->cursor_was_hidden = flip();
    e->redraw_text = flip();
    e->blink_counter = pick(1, 2);
    e->blink_period = pick(1, 3);
    std::strcpy(e->text, text);
    edit_box::show_text(e);
    e->position = pick(0, int32_t(std::strlen(text)));
    edit_box::find_cursor(e);
    if (!pick(0, 4)) e->maximum_length = 5;
    return e;
}
TEST_F(Ui, EditBoxes) {
    play([] {
        const std::string prefix = "EditBox::";
        for (uint32_t seed = 0; seed < kSeeds / 2; ++seed) {
            const Screen screen(seed);
            const char* const kTexts[] = {"", "abc", "several words in more than one line of the box", "one\ntwo\nthree lines", "averyverylongwordthatdoesnotfit"};
            const auto add = [&] { return add_edit_box(screen, kTexts[pick(0, 4)]); };
            if (seed < 4) run<EditBox*>(prefix + "EditBox", room<EditBox>());
            for (const char* const name : {"do_select_frame", "do_synchronize", "synchronize", "find_cursor", "clear_text", "show_text", "cut_text", "update", "do_clear"}) run(prefix + name, add());
            for (const char* const name : {"do_enter", "do_leave"}) run(prefix + name, add(), static_cast<XIIIControl*>(nullptr));
            for (const char* const name : {"is_full", "delete_character", "delete_before"}) run<bool>(prefix + name, add());
            for (const char* const name : {"scroll_horizontal", "scroll_vertical"}) run(prefix + name, add(), pick(-5, 50));
            for (const uint32_t c : {'x', ' ', '\t', '\n', 'A'}) run<bool>(prefix + "insert", add(), c);
            const auto type = [&](const char* name, uint32_t key, uint32_t flags) {
                EditBox* const e = add();
                Input* const input = Screen::input(e);
                input->key = key;
                input->flags = flags;
                run<bool>(prefix + name, e, input);
            };
            for (const uint32_t key : {9u, 13u, 27u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 46u, 65u}) type("do_key_down", key, uint32_t(!pick(0, 4) * 4));
            for (const uint32_t key : {0u, 8u, 9u, 10u, 11u, 13u, 32u, uint32_t('a'), 0x41u}) type("do_key_press", key, 0);
            for (const char* const name : {"do_mouse_click", "do_mouse_double_click", "do_mouse_down"}) type(name, 0, uint32_t(pick(0, 2)));

            EditBox* const e = add();
            for (int i = 0; i < 3; ++i) {
                run(prefix + "put_cursor_at", e, pick(-10, 100), pick(-20, 60));
                auto* const to = room<Point>();
                *to = {pick(-1, 60), pick(-1, 40)};
                e->offset_x = -pick(0, 20);
                run<bool>(prefix + "do_scroll_in_view", e, &to->x, &to->y);
                run<bool>(prefix + "get_last_line", e, &to->x);
                run(prefix + "on_position", e, uint32_t(pick(-1, 20)), pick(0, 200), 7);
            }
            for (const int32_t v : {-1, 0, 3, 5000}) {
                run<uint32_t>(prefix + "set_position", add(), v);
                run(prefix + "set_blink_period", e, v);
                run<uint32_t>(prefix + "set_maximum_length", e, v);
            }
            for (const char* const name : {"set_cursor_x", "set_cursor_y"}) run(prefix + name, e, pick(0, 9));
            for (const char* const name : {"set_recording", "set_spaces", "set_tabulators", "set_lines_allowed", "set_uses_keys", "set_editable"}) for (const bool on : {true, false}) run(prefix + name, e, on);
            run(prefix + "set_cursor_color", e, chars("rgb"));
            for (XIIIGraphicNode* const cursor : {canvas(1, 12), static_cast<XIIIGraphicNode*>(nullptr)}) run<XIIIGraphicNode*>(prefix + "set_cursor", e, cursor);
            auto* const buffer = guest::ptr<char>(guest::alloc(EditBox::kSize));
            for (const char* const text : {"12", " -34x", "+5.25", "abc", "", "99999999999", ".5", "1e3"}) {
                run<const char*>(prefix + "set_text", e, chars(text));
                run<char*>(prefix + "copy_text", e, buffer);
                for (const char* const name : {"get_long", "get_integer"}) run<int32_t>(prefix + name, e);
                run<double>(prefix + "get_double", e);
                Text* const text_of_box = run<Text*>(prefix + "get_text", e, room<Text>());
                run<Text*>(prefix + "assign_text", e, room<Text>(), text_of_box->data.get(), text_of_box->capacity, text_of_box->length);
            }
            run<char*>(prefix + "copy_text", e, static_cast<char*>(nullptr));
            for (const char* const text : {"new", static_cast<const char*>(nullptr)}) run<const char*>(prefix + "assign_chars", e, chars(text));
            run<uint32_t>(prefix + "assign_unsigned", e, 4000000000u);
            run<int32_t>(prefix + "assign_integer", e, -17);
            for (const double v : {0.0, -1.25, 1234567.891}) for (const int32_t digits : {0, 3, 9}) run<double>(prefix + "assign_double", e, v, digits, pick(0, 4));
            run(prefix + "do_populate", add());
            for (XIIIObject* const object : {static_cast<XIIIObject*>(e->cursor.get()), static_cast<XIIIObject*>(e->paper.get())}) run(prefix + "do_abort_reference_to", e, object);
            guest::free(guest::to_guest(buffer));
        }
    });
}

// ---- bevels, cells and the selector ---------------------------------------------------------------------
TEST_F(Ui, Bevels) {
    play([] {
        for (uint32_t seed = 0; seed < 2 * kSeeds; ++seed) {
            const Screen screen(seed);
            run<Bevel*>("Bevel::Bevel", room<Bevel>());
            Bevel* const b = screen.add<Bevel, bevel::construct>();
            XIIIControl* const c = screen.add_control();
            for (XIIIObject* const framed : {static_cast<XIIIObject*>(c), static_cast<XIIIObject*>(nullptr), static_cast<XIIIObject*>(c)}) run<XIIIObject*>("Bevel::set_framed", b, framed);
            for (const uint32_t style : {0x8011u, 0x11u}) {
                b->style = style;
                run<bool>("Bevel::can_force", b);
            }
            for (const char* const name : {"set_left_side", "set_top_side", "set_right_side", "set_bottom_side"}) run<XIIISprite*>(std::string("Bevel::") + name, b, pick(0, 5) ? screen.add_sprite() : nullptr);
            b->style = uint32_t(pick(0, 1) * 0x8000 + 0x11);
            run("Bevel::attach", b, c);
            for (const char* const name : {"draw_outer", "draw_inner"})
                for (const uint32_t side : {1u, 2u, 4u, 8u, 3u}) {
                    const int32_t thick = pick(1, 5), length = pick(12, 30);
                    run(std::string("Bevel::") + name, b, side == 1 || side == 4 ? canvas(thick, length) : canvas(length, thick), chars("rgb"), side);
                }
            run("Bevel::draw_outer", b, static_cast<XIIIGraphicNode*>(nullptr), chars("rgb"), 1u);
            run<bool>("Bevel::create_around", b, 10, 20, 0, 30, 2);
            b->sides = 0;
            run<bool>("Bevel::create_around", b, 10, 20, 40, 30, pick(0, 2));
            for (XIIISprite* const side : {b->bottom_side.get(), b->left_side.get()}) run("Bevel::do_abort_reference_to", b, side);
            b->sides = 0;
            run("Bevel::do_populate", b);
            bevel::set_framed(b, screen.add_scroll_bar(nullptr, flip()));
            run("Bevel::do_populate", b);
            run("Bevel::set_up", b, c, 0x21u, 0u);
        }
    });
}
TEST_F(Ui, Cells) {
    play([] {
        const auto make_complex = [](XIIICell* c) -> XIIICell* { return complex_cell::construct(static_cast<XIIIComplexCell*>(c)); };
        for (uint32_t seed = 0; seed < kSeeds; ++seed) {
            const Screen screen(seed, make_complex, sizeof(XIIIDesktop));
            auto* const cell = static_cast<XIIIComplexCell*>(screen.cell);
            run<XIIIComplexCell*>("XIIIComplexCell::XIIIComplexCell", room<XIIIComplexCell>());
            for (int i = 0; i < 3; ++i) {
                XIIIControl* const c = screen.add_control();
                c->side_of_cell = pick(0, 4);
                c->thickness = pick(1, 30);
            }
            run("XIIIComplexCell::find_free_room", cell);
            auto* const menu = room<XIIIItem>();
            auto* const entry = room<XIIIItem>();
            for (XIIIItem* const item : {menu, entry}) construct_xiii_list(kProgram, item);
            menu->append(entry);
            XIIIPage* const page = construct_page(kProgram, room<XIIIPage>());
            screen.cell->append(page);
            screen.add_paper(page, 50, 20);
            page->bevel_width = pick(0, 3);
            entry->control.value = guest::to_guest(page);
            menu->side = pick(0, 5);
            menu->bevel_style = 7;
            for (const bool popup : {true, false}) {
                menu->is_popup = popup;
                run<XIIIItem*>("XIIIComplexCell::set_menu", cell, menu);
            }
            auto* const b = room<control::Bounds>();
            for (const int32_t side : {0, 1, 2, 3, 4}) for (const bool like : {false, true}) run("XIIIControl::place_at_side", screen.add_control(), side, pick(1, 30), like, &b->left, &b->top, &b->width, &b->height);
            XIIISelector* const selector = make<XIIISelector, selector::construct>();
            run("XIIIComplexCell::do_attach", cell, selector);
            run("XIIIComplexCell::do_attach", cell, screen.add_sprite());
            for (XIIISprite* const s : {static_cast<XIIISprite*>(selector), static_cast<XIIISprite*>(nullptr), static_cast<XIIISprite*>(selector)}) run<XIIISprite*>("XIIIComplexCell::set_selector", cell, s);
            for (XIIIObject* const object : {static_cast<XIIIObject*>(menu), static_cast<XIIIObject*>(selector)}) run("XIIIComplexCell::do_abort_reference_to", cell, object);
            run("XIIIComplexCell::set_bounds", cell, 1, 2, 0, 5);
            run("XIIIComplexCell::do_clear", cell);

            XIIIDesktop* const desktop = run<XIIIDesktop*>("XIIIDesktop::XIIIDesktop", room<XIIIDesktop>());
            run<XIIISprite*>("XIIIDesktop::set_selector", desktop, selector);
            run<XIIISprite*>("XIIIDesktop::set_background", desktop, selector);
            XIIIModalCell* const modal = run<XIIIModalCell*>("XIIIModalCell::XIIIModalCell", room<XIIIModalCell>());
            modal->shade.value = guest::to_guest(screen.add_sprite());
            desktop->modal_cell.value = guest::to_guest(modal);
            run("XIIIModalCell::do_abort_reference_to", modal, modal->shade.get());
            run("XIIIDesktop::do_abort_reference_to", desktop, modal);
            screen.level->append(desktop);
            run("XIIIDesktop::do_activate", desktop);
            run("XIIIDesktop::fill_screen", desktop);
        }
    });
}
TEST_F(Ui, ModalSprites) {
    play([] {
        for (uint32_t seed = 0; seed < kSeeds; ++seed) {
            const Screen screen(seed);
            auto* const cell = make<XIIIModalCell, modal_cell::construct>();
            screen.level->append(cell);
            cell->shade.value = guest::to_guest(screen.add_sprite(cell));
            for (int i = 0; i < 3; ++i) screen.add_sprite(cell);
            for (const char* const name : {"move_to_first", "move_to_last"}) {
                XIIISprite* const s = screen.add_sprite(cell);
                s->modal = true;
                screen.add_sprite(cell);
                run(std::string("XIIISprite::") + name, s);
            }
        }
    });
}
TEST_F(Ui, Gauges) {
    play([] {
        for (uint32_t seed = 0; seed < kSeeds; ++seed) {
            const Screen screen(seed);
            Gauge* const g = run<Gauge*>("Gauge::Gauge", room<Gauge>());
            g->width = 200;
            g->height = 30;
            screen.level->append(g);
            for (const int32_t v : {5, 200, -40000, 0}) run<int32_t>("Gauge::set_minimum", g, v);
            for (const int32_t v : {300, -100000, 100000}) run<int32_t>("Gauge::set_maximum", g, v);
            if (flip()) g->bar.value = guest::to_guest(screen.add_sprite(g));
            for (int32_t direction = 0; direction < 5; ++direction) {
                run<int32_t>("Gauge::set_value", g, pick(-1000, 120000));
                run("Gauge::set_direction", g, direction);
                for (const char* const name : {"show_to_right", "show_to_left", "show_down", "show_up"}) run(std::string("Gauge::") + name, g);
                run("Gauge::do_select_frame", g);
            }
            for (int i = 0; i < 10; ++i) run<int32_t>("Gauge::scale", int32_t(g_random()) >> pick(0, 20), int32_t(g_random()) >> pick(0, 24), int32_t(g_random()) >> pick(0, 24));
        }
    });
}
TEST_F(Ui, Selectors) {
    play([] {
        const std::string prefix = "XIIISelector::";
        for (uint32_t seed = 0; seed < 2 * kSeeds; ++seed) {
            const Screen screen(seed);
            run<XIIISelector*>(prefix + "XIIISelector", room<XIIISelector>());
            const auto add = [&] {
                auto* const s = make<XIIISelector, selector::construct>();
                screen.cell->append(s);
                screen.add_control();
                s->left = s->top = 0;
                s->width = 390;
                s->height = 290;
                s->start_x = pick(0, 300);
                s->start_y = pick(0, 250);
                s->selecting = flip();
                s->can_select = flip();
                s->mouse_inside = pick(0, 3) != 0;
                s->frame_cell.value = guest::to_guest(selector::create_cell_behind(s, 0, 0, 0, 0));
                for (Ptr<XIIISprite>* const line : {&s->top_line, &s->bottom_line, &s->left_line, &s->right_line}) line->value = guest::to_guest(screen.add_sprite(s->frame_cell.get()));
                return s;
            };
            run(prefix + "allow", add());
            for (int i = 0; i < 4; ++i) {
                run(prefix + "do_select_frame", add());
                for (const char* const name : {"do_key_down", "do_mouse_down", "do_mouse_up", "do_mouse_leave"}) run<bool>(prefix + name, add(), Screen::input(nullptr));
            }
            XIIISelector* const s = add();
            run<XIIICell*>(prefix + "create_cell_behind", s, 0, 0, 0, 0);
            run<XIIISprite*>(prefix + "create_line", s, picture(4, 5));
            for (XIIIObject* const object : {static_cast<XIIIObject*>(s->top_line.get()), static_cast<XIIIObject*>(s->right_line.get()), static_cast<XIIIObject*>(s->frame_cell.get())}) run(prefix + "do_abort_reference_to", s, object);
            run(prefix + "do_clear", add());
            run(prefix + "create_frame", make<XIIISelector, selector::construct>(), 1, 2, 3, 4, chars("rgb")); // in no cell
        }
    });
}

// ---- sounds, films, cursors, joysticks ------------------------------------------------------------------
TEST_F(Ui, Media) {
    play([] {
        for (uint32_t seed = 0; seed < 4; ++seed) {
            const Screen screen(seed);
            for (const char* const name : {"MediaList", "SoundList"}) {
                XIIISortedList* const list = run<XIIISortedList*>(std::string(name) + "::" + name, room<XIIISortedList>());
                run<addr>(std::string(name) + "::create");
                if (name[0] == 'S') run<addr>("SoundList::create_node", list);
            }
            MovieList* const movies = run<MovieList*>("MovieList::MovieList", room<MovieList>());
            run<addr>("MovieList::create");
            run<addr>("MovieList::create_node", movies);
            for (const char* const name : {"SoundNode", "MovieNode"}) {
                run<addr>(std::string(name) + "::create");
                run<addr>(std::string(name) + "::" + name, room<MovieNode>());
                XIIIMediaNode* const media = name[0] == 'S' ? make<XIIIMediaNode, sound::construct>() : make<MovieNode, movie::construct>();
                media->receiver.value = guest::to_guest(screen.add_button<XIIIButton, button::construct>());
                for (const char* const event : {"on_play", "on_stop", "on_pause", "on_resume"}) run(std::string(name) + "::" + event, media);
                run<addr>(std::string(name) + "::load", media);
                run(std::string(name) + "::unload", media);
            }
            XIIIMediaNode* const sound = screen.sound("noise");
            for (const char* const name : {"position", "volume", "pan"}) run<int32_t>(std::string("SoundNode::") + name, sound); // nothing is loaded
            for (const char* const name : {"set_position", "set_volume", "set_pan"}) run<int32_t>(std::string("SoundNode::") + name, sound, 7);
            for (const char* const name : {"is_playing", "do_play", "do_pause", "do_resume", "do_stop"}) run<bool>(std::string("SoundNode::") + name, sound);
            run<XIIIMediaNode*>("SoundList::add_copy", movies, sound);
            run<XIIIMediaNode*>("SoundList::add_copy", movies, static_cast<XIIIMediaNode*>(nullptr));
            auto* const movie = make<MovieNode, movie::construct>();
            for (XIIIMediaNode* const clock : {sound, static_cast<XIIIMediaNode*>(nullptr), sound}) run<XIIIMediaNode*>("MovieNode::set_clock", movie, clock);
            for (const char* const name : {"position", "duration"}) run<uint32_t>(std::string("MovieNode::") + name, movie);
            run("MovieNode::do_update", movie);
            XIIISprite* const s = screen.add_sprite();
            sound->receiver.value = guest::to_guest(s);
            for (const uint32_t step : {1u, 48u}) {
                s->frame_counter = step;
                run("MovieNode::do_update", movie);
            }
            for (const uint32_t duration : {0u, 40u}) {
                movie->frame_duration = duration;
                run<uint32_t>("MovieNode::frames_per_pulse", movie);
            }
            run<XIIIGraphicNode*>("MovieNode::set_picture", movie, static_cast<XIIIGraphicNode*>(nullptr));
            run<XIIIGraphicNode*>("MovieNode::create_picture", movie, true);
            run("MovieNode::do_abort_reference_to", movie, sound);
            movie->picture.value = guest::to_guest(picture(3, 4));
            run("MovieNode::do_abort_reference_to", movie, movie->picture.get());

            XIIIList* const mice = run<XIIIList*>("MouseList::MouseList", room<XIIIList>());
            run<addr>("MouseList::create_node", mice);
            MouseNode* const mouse = run<MouseNode*>("MouseNode::MouseNode", room<MouseNode>());
            run<addr>("MouseNode::load", mouse);
            for (const char* const name : {"MouseNode::unload", "MouseNode::select"}) run(name, mouse);
            XIIIList* const joysticks = run<XIIIList*>("JoystickList::JoystickList", room<XIIIList>());
            run<addr>("JoystickList::create_node", joysticks);
            run("JoystickList::find_all", joysticks);
            for (const int32_t events : {0, 1, 3}) run<int32_t>("JoystickNode::set_emulation", run<XIIINode*>("JoystickNode::JoystickNode", room<XIIINode>()), events);
            run("JoystickNode::unload", run<XIIINode*>("JoystickNode::JoystickNode", room<XIIINode>()));
        }
    });
}

// ---- effects --------------------------------------------------------------------------------------------
TEST_F(Ui, EffectsDestructorContinuesPastDetachedHead) {
    play([] {
        auto* const manager = room<HGEffectManager>();
        construct_list(kProgram, manager);
        Node* const detached = manager->append(construct_node(kProgram, room<Node>()));
        Node* const tail = manager->append(construct_node(kProgram, room<Node>()));
        detached->list.value = 0;
        run("HGEffects::~HGEffects", manager);
        EXPECT_EQ(manager->table, kProgram.at(kProgram.object));
        EXPECT_EQ(manager->count, 1);
        EXPECT_EQ(manager->last.get(), detached);
        EXPECT_FALSE(detached->next);
        EXPECT_FALSE(tail->list);
        EXPECT_FALSE(tail->previous);
    });
}
TEST_F(Ui, Effects) {
    play([] {
        const Screen screen(1);
        auto* const manager = run<HGEffectManager*>("HGEffectManager::HGEffectManager", room<HGEffectManager>(), screen.cell, 24u);
        for (int32_t i = 0; i < HGEffectManager::kPictures; ++i)  // the pictures are in the game's archive, which is not open here
            for (int n = 0; n < 3; ++n) {
                auto* const f = make<Frame, frame::construct>();
                f->duration = 2;
                f->data = guest::to_guest(picture(10 + n, 10));
                manager->pictures.get()[i]->append(f);
            }
        for (uint32_t seed = 0; seed < 6; ++seed) {
            base::Random(kProgram).seed(seed * 1000003);
            for (const int32_t kind : {1, 3, 4, 5, 6, 8, 9, 2, 0, 10}) run<HGEffect*>("HGEffectManager::add", manager, kind, pick(0, 300), pick(0, 300));
            for (int step = 0; step < 6; ++step) {
                for (Node* n = manager->first.get(); n; n = n->next.get()) run<bool>("HGEffect::advance", guest::ptr<HGEffect>(static_cast<DataNode*>(n)->data));
                run<bool>("HGEffectManager::advance", manager);
            }
            auto* const e = guest::ptr<HGEffect>(static_cast<DataNode*>(manager->first.get())->data);
            for (Node* n = e->first.get(); n; n = n->next.get()) {
                auto* const p = guest::ptr<HGEffectParticle>(static_cast<DataNode*>(n)->data);
                if (pick(0, 9)) continue;
                p->visible = p->sequence && flip();
                p->z = pick(-3, 3);
                p->step = pick(0, 1) * p->first_step;
                p->last_step = pick(-1, 1) * p->step;
                p->alive = flip();
                run<bool>("HGEffectParticle::advance", p, 10, 20);
                run("HGEffectParticle::on_select_frame", p);
                if (p->sequence) p->frame.value = p->sequence->last.value;
                run("HGEffectParticle::on_select_frame", p);
            }
            for (int step = 0; step < 60; ++step) effect_manager::advance(manager);
            run("HGEffect::finish", e);
        }
        run<HGEffectManager*>("HGEffectManager::HGEffectManager", room<HGEffectManager>(), screen.cell, 24u); // the second one is refused
        run("HGEffectManager::~HGEffectManager", manager);
        for (const port::Binding& b : ui::bindings()) if (std::string_view(b.name).starts_with("start of degree")) run(b.name);
    });
}
TEST_F(Ui, Water) {
    play([] {
        const Screen screen(2);
        HGWater* const w = run<HGWater*>("HGWater::HGWater", room<HGWater>(), 20, 15);
        for (const float loss : {0.f, 0.125f, 0.3f}) {
            run("HGWater::set_movement", w, loss, pick(1, 6), pick(1, 60));
            run("HGWater::set_color", w, 0x4a69u, 9u);
            if (loss > 0.2f) w->green = 0;
            run("HGWater::advance_by", w, pick(0, 5));
            for (int i = 0; i < 20; ++i) run("HGWater::advance", w);
            run("HGWater::drop", w, 30, 5);
            run<XIIIGraphicNode*>("HGWater::draw", w);
        }
    });
}
} // namespace
