// Graphics, their pixels, the screen, the pointer and films: the same steps with the original and with ours must give the same pixels.
#include "original.h"
#include "platform/archive.h"
#include "platform/film.h"
#include "platform/pixels.h"
#include "platform/pointer.h"
#include "platform/screen.h"
#include <algorithm>
#include <array>
#include <random>

namespace hgn::platform::test {
namespace {
struct Drawing {                                  // of the original
    port::Original<addr(const char*)> load = original<addr(const char*)>(0x1000fae0);
    port::Original<addr(int, int, const Color*)> create = original<addr(int, int, const Color*)>(0x1000e610);
    port::Original<void(addr)> destroy = original<void(addr)>(0x1000e710);
    port::Original<Pixels*(addr)> lock = original<Pixels*(addr)>(0x100105f0);
    port::Original<void(Pixels*)> unlock = original<void(Pixels*)>(0x100106f0);
    port::Original<addr()> background = original<addr()>(0x1001a540);
};
std::vector<Pixel> content(Pixels* p) {
    const Pixel* const first = p->at(0, 0);
    return {first, first + p->description.width * p->description.height};
}
void expect_equal(addr theirs, Graphic* ours, const std::string& what) {
    ASSERT_EQ(theirs != 0, ours != nullptr) << what;
    if (!ours) return;
    const Drawing o;
    Pixels *const p = o.lock(theirs), *const q = lock_graphic(ours);
    ASSERT_EQ(p->description.width, q->description.width) << what;
    ASSERT_EQ(p->description.height, q->description.height) << what;
    ASSERT_EQ(p->description.pitch, q->description.pitch) << what;
    ASSERT_TRUE(content(p) == content(q)) << what;
    o.unlock(p);
    unlock_graphic(q);
}
struct Pair { addr theirs; Graphic* ours; };
Pair noise(std::mt19937& random, int width, int height, int colors) { // few colours, so that the colour keys find some
    const Drawing o;
    const Text color;
    color.as<Color>() = {};
    const Pair g{o.create(width, height, &color.as<Color>()), create_graphic(width, height, &color.as<Color>())};
    Pixels *const p = o.lock(g.theirs), *const q = lock_graphic(g.ours);
    for (int i = 0; i < width * height; ++i) p->at(0, 0)[i] = q->at(0, 0)[i] = Pixel(random() % uint32_t(colors) * 0x1083);
    o.unlock(p);
    unlock_graphic(q);
    return g;
}
void destroy(const Pair& g) { Drawing().destroy(g.theirs); destroy_graphic(g.ours); }
int between(std::mt19937& random, int low, int high) { return low + int(random() % uint32_t(high - low + 1)); }
void put_key(std::mt19937& random, ColorKey& key) {
    const auto color = [&] { const uint32_t v = random() % 12 * 0x1083; return Color{uint8_t(get_blue(v)), uint8_t(get_green(v)), uint8_t(get_red(v))}; };
    key = {ColorKey::Mode(random() % 4), color(), 0, color(), 0};
}
} // namespace

TEST_F(Original, Colors) {
    play([] {
        std::mt19937 random(5);
        const Text color;
        for (int i = 0; i < 2000; ++i) {
            const uint32_t red = random() % 300, green = random() % 300, blue = random() % 300, pixel = random() & 0xffff;
            ASSERT_EQ(original<uint32_t(uint32_t, uint32_t, uint32_t)>(0x1000e300)(red, green, blue) & 0xffff, get_color(red, green, blue) & 0xffff);
            ASSERT_EQ(original<uint32_t(uint32_t)>(0x1000e320)(pixel), get_red(pixel));
            ASSERT_EQ(original<uint32_t(uint32_t)>(0x1000e340)(pixel), get_green(pixel));
            ASSERT_EQ(original<uint32_t(uint32_t)>(0x1000e360)(pixel), get_blue(pixel));
            color.as<Color>() = {uint8_t(red), uint8_t(green), uint8_t(blue)};
            ASSERT_EQ(original<uint32_t(const Color*)>(0x1000e3a0)(&color.as<Color>()), convert_rgb(&color.as<Color>()));
        }
        for (const uint32_t memory : {2u, 1u, 0u}) {
            ASSERT_EQ(original<uint32_t(uint32_t)>(0x1001a550)(memory), set_graphic_memory(memory));
            ASSERT_EQ(original<uint32_t()>(0x1001a570)(), get_graphic_memory());
            const Pair g = noise(random, 7, 5, 9);
            ASSERT_EQ(original<bool(addr)>(0x1001c6f0)(g.theirs), volatile_graphic(g.ours)) << memory;
            ASSERT_EQ(original<bool(addr)>(0x1001c760)(g.theirs), lost_graphic(g.ours));
            ASSERT_EQ(original<bool(addr)>(0x10010690)(g.theirs), safe_to_lock_graphic(g.ours)) << memory;
            ASSERT_EQ(original<addr(addr)>(0x1000e730)(g.theirs), guest::to_guest(select_graphic(g.ours)));
            destroy(g);
        }
        original<void()>(0x1001a560)();
        reset_graphic_memory();
        ASSERT_EQ(original<uint32_t()>(0x1001a570)(), get_graphic_memory());
        const Drawing o;
        EXPECT_EQ(o.create(0, 5, &color.as<Color>()), 0u);
        EXPECT_EQ(create_graphic(0, 5, &color.as<Color>()), nullptr);
    });
}
TEST_F(Original, PicturesOfTheGame) {
    play([] {
        const Drawing o;
        const std::filesystem::path game = std::getenv("HGN_GAME_DIR");
        const Text name;
        const auto put = [&](const std::string& s) { std::memcpy(static_cast<char*>(name), s.c_str(), s.size() + 1); };
        const auto compare = [&](const std::string& s) {
            put(s);
            const addr x = o.load(name);
            Graphic* const y = load_graphic(name);
            expect_equal(x, y, s);
            if (x) o.destroy(x);
            if (y) destroy_graphic(y);
        };
        int pictures = 0, alphas = 0;
        const auto compare_alpha = [&](const std::string& s) {
            put(s);
            Alpha *const x = original<Alpha*(const char*)>(0x100119c0)(name), *const y = load_alpha(name);
            ASSERT_EQ(x != nullptr, y != nullptr) << s;
            if (!x) return;
            ++alphas;
            ASSERT_EQ(std::memcmp(x, y, offsetof(Alpha, shares)), 0) << s;
            ASSERT_EQ(std::memcmp(x->shares.get(), y->shares.get(), x->bytes), 0) << s;
            original<void(Alpha*)>(0x10011970)(x);
            destroy_alpha(y);
        };
        for (const auto& entry : std::filesystem::recursive_directory_iterator(game)) {
            std::string file = std::filesystem::relative(entry.path(), game).string(), end = entry.path().extension().string();
            std::ranges::replace(file, '/', '\\');
            std::ranges::transform(end, end.begin(), [](char c) { return char(std::tolower(c)); });
            if (end == ".bmp") { compare("C:\\Hooligans\\" + file); ++pictures; }
            if (end != ".x13") continue;
            put(file);
            const addr x = original<addr(const char*, bool)>(0x1001a5e0)(name, false);
            Archive* const y = open_compound(name, false);
            if (!x || !y) continue;
            original<addr(addr)>(0x1001a590)(x);
            set_compound(y);
            for (const auto& e : y->list()) {
                const std::string_view n = e.name;
                if (n.ends_with(".bmp") && pictures++ % 3 == 0) compare(pictures % 2 ? e.name : std::string(n.substr(0, n.size() - 4)));
                if (n.ends_with(".a13")) compare_alpha(e.name);
                if (HasFatalFailure()) return;
            }
            ASSERT_EQ(original<int(addr, int, uint32_t)>(0x1001cb20)(guest::ref<addr>(x), 0, kFromHere), seek_file(y->file, 0, kFromHere)); // the place in the archive
            compare("missing");
            compare("x");
            compare_alpha("missing");
            original<addr(addr)>(0x1001a590)(0);
            set_compound(nullptr);
            original<bool(addr)>(0x1001aa00)(x);
            close_compound(y);
        }
        EXPECT_GT(pictures, 3000);
        EXPECT_EQ(alphas, 200);
    });
}
TEST_F(Original, Alphas) {
    play([] {
        std::mt19937 random(6);
        const Text bytes("", 5000), a("", 1000), b("", 1000);
        for (int i = 0; i < 5000; ++i) bytes[i] = char(random());
        for (int i = 0; i < 300; ++i) {
            const uint32_t w = random() % 12, h = random() % 12, format = random() % 5, first_row = random() % 3;
            const int32_t pitch = int32_t(w * 4 + random() % 5);
            const auto* const from = i % 50 ? reinterpret_cast<const uint8_t*>(static_cast<char*>(bytes)) + 100 : nullptr;
            Alpha* const x = original<Alpha*(uint32_t, uint32_t, const uint8_t*, int32_t, uint32_t, uint32_t)>(0x10011940)(w, h, from, pitch, format, first_row);
            Alpha* const y = create_alpha(w, h, from, pitch, format, first_row);
            ASSERT_EQ(x != nullptr, y != nullptr);
            auto& size_x = a.as<std::array<int32_t, 2>>(); auto& size_y = b.as<std::array<int32_t, 2>>();
            original<void(Alpha*, int32_t*, int32_t*)>(0x10012100)(x, &size_x[0], &size_x[1]);
            get_alpha_size(y, &size_y[0], &size_y[1]);
            ASSERT_EQ(size_x, size_y);
            auto *const out_x = &a.as<uint8_t>(), *const out_y = &b.as<uint8_t>();
            ASSERT_EQ(original<bool(Alpha*, uint8_t*)>(0x10011700)(x, out_x), extract_alpha(y, out_y));
            if (!x) continue;
            ASSERT_EQ(std::memcmp(x, y, offsetof(Alpha, shares)), 0);
            ASSERT_EQ(std::memcmp(out_x, out_y, w * h), 0);
            original<void(Alpha*)>(0x10011970)(x);
            destroy_alpha(y);
        }
    });
}
TEST_F(Original, Copies) {
    play([] {
        const Drawing o;
        std::mt19937 random(7);
        const Text place;
        for (int i = 0; i < 3000; ++i) {
            const Pair from = noise(random, between(random, 1, 40), between(random, 1, 40), 12), to = noise(random, between(random, 1, 60), between(random, 1, 50), 12);
            const bool itself = i % 7 == 0;
            const addr target = itself ? from.theirs : to.theirs;
            Graphic* const our_target = itself ? from.ours : to.ours;
            const std::string what = "copy " + std::to_string(i);
            if (i % 3 == 0) {
                Blit& blit = place.as<Blit>();
                blit = {between(random, -45, 65), between(random, -45, 55), {}, {}};
                put_key(random, blit.key);
                original<void(addr, addr, const Blit*)>(0x10013370)(from.theirs, target, &blit);
                graphic_to_graphic(from.ours, our_target, &blit);
            } else if (i % 3 == 1) {
                struct Arguments { Copy copy; ColorKey key; };
                auto& a = place.as<Arguments>();
                a.copy = {between(random, -10, 45), between(random, -10, 45), between(random, -10, 65), between(random, -10, 55), between(random, -2, 40), between(random, -2, 40)};
                a.key.mode = ColorKey::None;
                original<void(addr, addr, const Copy*, const ColorKey*, bool)>(0x10014830)(from.theirs, target, &a.copy, &a.key, i % 2);
                partial_graphic_to_graphic(from.ours, our_target, &a.copy, &a.key, i % 2);
            } else {
                put_key(random, place.as<ColorKey>());
                original<void(addr, addr, const ColorKey*)>(0x10013990)(from.theirs, target, &place.as<ColorKey>());
                stretch_graphic_to_graphic(from.ours, our_target, &place.as<ColorKey>());
            }
            expect_equal(from.theirs, from.ours, what);
            expect_equal(to.theirs, to.ours, what);
            if (HasFatalFailure()) return;
            destroy(from);
            destroy(to);
        }
    });
}
TEST_F(Original, PixelFunctions) {
    play([] {
        const Drawing o;
        std::mt19937 random(8);
        const auto expect_same_place = [](const Pixels* p, const Pixels* q) {
            ASSERT_EQ(original<int32_t(const Pixels*)>(0x100107d0)(p), get_pixel_x(q));
            ASSERT_EQ(original<int32_t(const Pixels*)>(0x10010840)(p), get_pixel_y(q));
            ASSERT_EQ(p->selected.value - p->description.pixels.value, q->selected.value - q->description.pixels.value);
            ASSERT_EQ(p->row.value - p->description.pixels.value, q->row.value - q->description.pixels.value);
        };
        const Text format_x, format_y;
        for (int i = 0; i < 4000; ++i) {
            const int w = between(random, 8, 40), h = between(random, 8, 40);
            const Pair to = noise(random, w, h, 60000), from = noise(random, w, h, i % 2 ? 60000 : 6);
            Pixels *const p = o.lock(to.theirs), *const q = lock_graphic(to.ours), *const s = o.lock(from.theirs), *const t = lock_graphic(from.ours);
            Alpha* const alpha = make<Alpha>();
            alpha->width = uint32_t(w); alpha->height = uint32_t(h); alpha->bytes = 8000;
            alpha->shares.value = allocate(alpha->bytes);
            for (uint32_t k = 0; k < alpha->bytes; ++k) alpha->shares.get()[k] = uint8_t(random() % 3 ? random() : random() % 2 * 255);
            const int x = between(random, 0, w - 1), y = between(random, 0, h - 1), u = between(random, 0, w - 1), v = between(random, 0, h - 1);
            // Rectangles that stay inside of both, to each side
            const int left = std::min(x, u), top = std::min(y, v), right = w - std::max(x, u), bottom = h - std::max(y, v);
            const int rw = random() % 2 ? between(random, 0, right) : -between(random, 0, left), rh = random() % 2 ? between(random, 0, bottom) : -between(random, 0, top);
            const uint32_t color = random() & 0xffff, other = random() % 6 * 0x1083;
            const auto share = uint8_t(random() % 4 ? random() : random() % 2 * 255);
            original<void(Pixels*, int, int)>(0x10010730)(p, x, y); select_pixel_at(q, x, y);
            original<void(Pixels*, int, int)>(0x10010730)(s, u, v); select_pixel_at(t, u, v);
            switch (i % 14) {
            case 0: original<void(Pixels*, int, int, uint32_t)>(0x10010b10)(p, u - x, v - y, color); next_line(q, u - x, v - y, color); break;
            case 1: original<void(Pixels*, int, int, uint32_t)>(0x10010b10)(p, i % 4 ? 0 : u - x, i % 4 ? v - y : 0, color); next_line(q, i % 4 ? 0 : u - x, i % 4 ? v - y : 0, color); break;
            case 2: original<void(Pixels*, int, int, uint32_t)>(0x10010d00)(p, rw, rh, color); fill_next_rectangle(q, rw, rh, color); break;
            case 3: original<void(Pixels*, Pixels*, uint8_t)>(0x10010df0)(p, s, share); blend_pixel(q, t, share); break;
            case 4: original<void(Pixels*, Pixels*, uint8_t, int, int)>(0x10010f50)(p, s, share, rw, rh); blend_plain(q, t, share, rw, rh); break;
            case 5: original<void(Pixels*, Pixels*, uint8_t, uint32_t, int, int)>(0x10011100)(p, s, share, other, rw, rh); blend_transparent(q, t, share, other, rw, rh); break;
            case 6: original<void(Pixels*, Pixels*, Alpha*, int, int)>(0x10012750)(p, s, alpha, rw, rh); blend_alpha(q, t, alpha, rw, rh); break;
            case 7: original<void(Pixels*, Alpha*, uint32_t, int, int)>(0x10012920)(p, alpha, color, rw, rh); blend_mask(q, alpha, color, rw, rh); break;
            case 8:
                original<void(Pixels*, uint32_t, uint32_t, uint32_t, uint32_t, int, int)>(0x1001bc90)(s, other, color, 0x1083, ~color, w - u, h - v);
                replace_ink_and_paper(t, other, color, 0x1083, ~color, w - u, h - v);
                break;
            case 9: original<void(Pixels*, uint32_t, uint32_t, uint32_t, int, int)>(0x1001bd90)(s, other, color, ~color, -u, -v); replace_paper(t, other, color, ~color, -u, -v); break;
            case 10:
                original<void(Pixels*, int)>(0x100107e0)(p, u); select_pixel_x(q, u);
                original<void(Pixels*, int)>(0x10010850)(s, y); select_pixel_y(t, y);
                break;
            case 11:
                original<void(Pixels*, int)>(0x10010810)(p, u - x); move_pixel_x(q, u - x);
                original<void(Pixels*)>(0x100108d0)(s); next_pixel_x(t);
                expect_same_place(s, t);
                original<void(Pixels*, int)>(0x10010940)(s, x); next_pixel_line(t, x);
                break;
            case 12:
                ASSERT_EQ(original<uint32_t(Pixels*)>(0x10010980)(p), get_pixel_color(q));
                ASSERT_EQ(original<uint32_t(Pixels*, uint32_t)>(0x10010990)(p, color), set_pixel_color(q, color));
                ASSERT_EQ(original<uint32_t(Pixels*, int, int)>(0x10010a70)(p, u, v), get_pixel_color_at(q, u, v));
                ASSERT_EQ(original<uint32_t(Pixels*, int, int, uint32_t)>(0x10010ac0)(p, u, v, color), set_pixel_color_at(q, u, v, color));
                break;
            default: {
                auto *const fx = &format_x.as<uint32_t>(), *const fy = &format_y.as<uint32_t>();
                original<void(Pixels*, uint32_t*, uint32_t*, uint32_t*, uint32_t*, uint32_t*, uint32_t*, int32_t*)>(0x1001c2f0)(p, fx, fx + 1, fx + 2, fx + 3, fx + 4, fx + 5, &format_x.as<std::array<int32_t, 7>>()[6]);
                get_pixel_format(q, fy, fy + 1, fy + 2, fy + 3, fy + 4, fy + 5, &format_y.as<std::array<int32_t, 7>>()[6]);
                for (int k = 0; k < 7; ++k) ASSERT_EQ(fx[k], fy[k]) << k;
                ASSERT_EQ(original<addr(Pixels*, int, int)>(0x1001c380)(p, u, v) - p->description.pixels.value, guest::to_guest(get_pixel_address(q, u, v)) - q->description.pixels.value);
                ASSERT_EQ(original<uint32_t(addr, int, int)>(0x10010330)(to.theirs, u * 2, v * 2), get_graphic_pixel(to.ours, u * 2, v * 2));
            }
            }
            expect_same_place(p, q);
            expect_same_place(s, t);
            ASSERT_TRUE(content(p) == content(q)) << "function " << i % 14 << " size " << rw << "x" << rh << " share " << int(share);
            ASSERT_TRUE(content(s) == content(t)) << "function " << i % 14;
            if (HasFatalFailure()) return;
            o.unlock(p); o.unlock(s);
            unlock_graphic(q); unlock_graphic(t);
            destroy_alpha(alpha);
            destroy(to); destroy(from);
        }
    });
}
TEST_F(Original, Screen) {
    play([] {
        const Drawing o;
        std::mt19937 random(9);
        std::vector<Pixel> shown;
        set_show([&](const Shown& s) { shown.assign(s.pixels, s.pixels + size_t(s.width) * size_t(s.height)); });
        ASSERT_EQ(original<int()>(0x1000d9f0)(), screen_width());
        ASSERT_EQ(original<int()>(0x1000da00)(), screen_height());
        ASSERT_EQ(original<int()>(0x1000da10)(), bits_per_pixel());
        const Text a, b, file("Pointer");
        // A pointer from a file of our own: 12 x 9 pixels with 24 bits, some of them in the colour that is left out
        {
            std::vector<uint8_t> bytes(54 + 36 * 9);
            const uint32_t head[] = {uint32_t(bytes.size()), 0, 54, 40, 12, 9, 1 | 24 << 16, 0, 0, 0, 0, 0, 0};
            bytes[0] = 'B'; bytes[1] = 'M';
            std::memcpy(&bytes[2], head, sizeof head);
            for (int i = 54; i < int(bytes.size()); i += 3) if (random() % 2) { bytes[size_t(i)] = bytes[size_t(i) + 2] = 0xff; } else bytes[size_t(i) + 1] = uint8_t(random());
            const Text path("C:\\Hooligans\\pointer.bmp"), data({reinterpret_cast<const char*>(bytes.data()), bytes.size()});
            const addr f = open_file(path, kWrite, kCreate, 0);
            ASSERT_TRUE(write_all(f, static_cast<char*>(data), uint32_t(bytes.size())));
            close_file(f);
            Pointer *const p = original<Pointer*(const char*)>(0x10014c90)(path), *const q = load_pointer(path);
            ASSERT_TRUE(p && q);
            expect_equal(p->graphic.value, q->graphic.get(), "pointer");
            original<void()>(0x10014db0)(); enable_pointer();   // nothing is selected yet
            original<void(Pointer*)>(0x10014d90)(p); select_pointer(q);
            original<void(int, int)>(0x10015010)(4, 3); set_pointer_offset(4, 3);
            EXPECT_EQ(original<addr(const char*)>(0x10014c90)(file) != 0, load_pointer(file) != nullptr);
        }
        const auto their_mouse = [](int x, int y) { guest::ref<int>(port::place("xiiigame", 0x10047d98)) = x; guest::ref<int>(port::place("xiiigame", 0x10047d9c)) = y; };
        for (int round = 0; round < 60; ++round) {
            expect_equal(o.background(), get_background(), "background before round " + std::to_string(round));
            if (HasFatalFailure()) return;
            for (int i = 0; i < 8; ++i) {
                const int x = between(random, -100, 850), y = between(random, -100, 650), w = between(random, -5, 500), h = between(random, -5, 400);
                Viewport* const p = original<Viewport*(int, int, int, int)>(0x1000dfe0)(x, y, w, h);
                Viewport* const q = create_viewport(x, y, w, h);
                ASSERT_EQ(p != nullptr, q != nullptr) << x << " " << y << " " << w << " " << h;
                if (!p) continue;
                if (i % 2) {
                    const int left = between(random, -300, 850), top = between(random, -300, 650);
                    original<void(Viewport*, int, int)>(0x1000e160)(p, left, top);
                    move_viewport(q, left, top);
                }
                auto &bx = a.as<std::array<int32_t, 4>>(), &by = b.as<std::array<int32_t, 4>>();
                ASSERT_TRUE(original<bool(Viewport*, int*, int*, int*, int*)>(0x10012b20)(p, &bx[0], &bx[1], &bx[2], &bx[3]));
                ASSERT_TRUE(get_viewport_bounds(q, &by[0], &by[1], &by[2], &by[3]));
                ASSERT_EQ(bx, by);
                const Pair g = noise(random, between(random, 1, 200), between(random, 1, 200), 12);
                if (i % 3) {
                    a.as<Blit>() = {between(random, -200, 300), between(random, -200, 300), {}, {}};
                    put_key(random, a.as<Blit>().key);
                    original<void(addr, Viewport*, const Blit*)>(0x10013d20)(g.theirs, p, &a.as<Blit>());
                    graphic_to_viewport(g.ours, q, &a.as<Blit>());
                } else {
                    put_key(random, a.as<ColorKey>());
                    original<void(addr, Viewport*, const ColorKey*)>(0x10013fe0)(g.theirs, p, &a.as<ColorKey>());
                    stretch_graphic_to_viewport(g.ours, q, &a.as<ColorKey>());
                }
                destroy(g);
                original<void(Viewport*)>(0x1000e110)(p);
                destroy_viewport(q);
            }
            if (round % 5 == 4) { original<void()>(0x10014dd0)(); disable_pointer(); } else { original<void()>(0x10014db0)(); enable_pointer(); }
            g_mouse_x = between(random, -1, 799);
            g_mouse_y = between(random, 0, 599);
            their_mouse(g_mouse_x, g_mouse_y);
            original<void()>(0x1000da20)(); begin_screen_update();
            original<void()>(0x1000daa0)(); end_screen_update();
            ASSERT_TRUE(shown == shown_by_original()) << "round " << round;
        }
    });
}
TEST_F(Original, Films) {
    play([] {
        const Drawing o;
        const std::filesystem::path game = std::getenv("HGN_GAME_DIR");
        std::vector<std::string> names{"missing"};
        for (const auto& entry : std::filesystem::directory_iterator(game)) if (entry.path().extension() == ".m13") names.push_back(entry.path().filename().string());
        ASSERT_GT(names.size(), 3u);
        const Text sizes, black;
        black.as<Color>() = {};
        auto& size = sizes.as<std::array<int32_t, 6>>();
        for (size_t i = 0; i < std::min<size_t>(names.size(), 8); ++i) {
            const Text name(i % 2 ? names[i] : names[i].substr(0, names[i].find('.')));
            const addr p = original<addr(const char*, int32_t*, int32_t*, int32_t*)>(0x100162b0)(name, &size[0], &size[1], &size[2]);
            Film* const q = open_movie(name, &size[3], &size[4], &sizes.as<std::array<uint32_t, 6>>()[5]);
            ASSERT_EQ(p != 0, q != nullptr) << name.text();
            for (int k = 0; k < 3; ++k) ASSERT_EQ(size[size_t(k)], size[size_t(k) + 3]) << name.text();
            if (!p) continue;
            const auto both = [&](addr at, bool (*ours)(Film*)) { EXPECT_EQ(original<bool(addr)>(at)(p), ours(q)) << name.text() << " " << std::hex << at; };
            const auto play_both = [&](int loops) { EXPECT_EQ(original<bool(addr, int)>(0x10016500)(p, loops), play_movie(q, loops)); };
            play_both(1);                         // no graphic yet
            both(0x10016560, &pause_movie);
            const int w = size[0], h = size[1], duration = get_movie_duration(q);
            const Pair wrong{o.create(w + 1, h, &black.as<Color>()), create_graphic(w + 1, h, &black.as<Color>())}, right{o.create(w, h, &black.as<Color>()), create_graphic(w, h, &black.as<Color>())};
            const auto display = [&](const Pair& g) { return original<bool(addr, addr)>(0x10016410)(p, g.theirs) == set_movie_display(q, g.ours); };
            EXPECT_TRUE(display(wrong));
            EXPECT_TRUE(display(right));
            EXPECT_EQ(original<int(addr)>(0x100164a0)(p), get_movie_duration(q));
            both(0x100164d0, &playing_movie);
            play_both(0);                         // not even once
            both(0x100164d0, &playing_movie);
            for (const int about : {duration / 2, duration / 3, 0}) {
                const int position = about * 12 / 1000 * 1000 / 12 + 40; // in the middle of a picture, of 12 in a second
                EXPECT_EQ(original<int(addr, int)>(0x10016470)(p, position), set_movie_position(q, position));
                EXPECT_EQ(original<int(addr)>(0x10016440)(p), get_movie_position(q));
                play_both(1);
                play_both(1);
                both(0x100164d0, &playing_movie);
                original<void()>(0x1000da20)(); begin_screen_update();
                expect_equal(right.theirs, right.ours, name.text() + " at " + std::to_string(position));
                EXPECT_LT(std::abs(original<int(addr)>(0x10016440)(p) - get_movie_position(q)), 60);
                both(0x10016560, &pause_movie);
                both(0x100164d0, &playing_movie);
                both(0x10016590, &resume_movie);
                both(0x10016530, &stop_movie);
                EXPECT_EQ(original<int(addr)>(0x10016440)(p), get_movie_position(q));
            }
            original<int(addr, int)>(0x10016470)(p, duration); set_movie_position(q, duration);
            play_both(1);                         // from the start
            both(0x100164d0, &playing_movie);
            original<int(addr, int)>(0x10016470)(p, duration + 5); set_movie_position(q, duration + 5);
            original<void()>(0x1000da20)(); begin_screen_update();
            both(0x100164d0, &playing_movie);     // over
            EXPECT_EQ(original<int(addr)>(0x10016440)(p), get_movie_position(q));
            original<void(addr)>(0x100163c0)(p); close_movie(q);
            destroy(wrong);
            destroy(right);
        }
        EXPECT_EQ(original<int(addr)>(0x10016440)(0), get_movie_position(nullptr));
    });
}
} // namespace hgn::platform::test
