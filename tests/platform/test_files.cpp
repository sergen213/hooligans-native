#include "original.h"
#include "platform/archive.h"
#include "platform/clock.h"
#include "platform/names.h"
#include "platform/settings.h"
#include "platform/text.h"
#include <fstream>
#include <random>
#include <vector>

namespace fs = std::filesystem;
using namespace hgn;
using namespace hgn::platform;
using namespace hgn::platform::test;

namespace {
std::string content(const fs::path& file) { std::ifstream in(file, std::ios::binary); return {std::istreambuf_iterator<char>(in), {}}; }
const std::vector<std::string> kNames = {
    "", " ", ".", "a", "a.", ".b", "ab", "a.b", "level1", "level1.x13", "LEVEL1.X13", "readme.txt", "x.abc", "x.exe", "x.BAT", "x.c13 ", "  x.c13", "a.b.c13", "a..b", "a b.s13",
    "\\", "\\\\server\\share\\x.txt", "\\x.txt", "x\\", "x\\\\", "save\\save1.x13", "save\\", "a\\b\\c.wav", "a\\b.x\\c", "C:", "C:\\", "c:\\x", "C:\\x.", "C:\\.x", "C:\\x.txt", "c:\\x.TXT", "C:\\a\\x.S13",
    "C:\\a\\\\x.s13", "C:\\a.\\x.s13", "C:\\a.b\\x", "C:\\a?.txt", "C:\\a+b.txt", "C:\\a;b.txt", "C:\\a=b.txt", "C:\\a'(b).txt", "C:\\\xe4.txt", "C:\\x.unknown", "D:\\x.wav", "E:\\x.wav", "1:\\x.wav",
    "C:\\Hooligans", "C:\\Hooligans\\level\\level1", "C:\\Hooligans\\level\\LEVEL1.X13", "C:\\Hooligans\\level\\level1.x13  ", "C:\\Hooligans\\level\\level77.x13", "C:x.txt", "x.*", "*.x13", "C:\\Hooligans\\hooligans"};
const std::vector<uint32_t> kTypes = {0, 1, 2, 3, 4, 8, 10, 11, 18, 19, 255, 256, ~0u};

TEST_F(Original, Names) {
    play([] {
        const Text in, a, b;
        const auto both = [&](const std::string& what, auto&& theirs, auto&& ours) {
            std::memset(a, 0x5a, 1024); std::memset(b, 0x5a, 1024);
            const bool x = theirs(static_cast<char*>(a)), y = ours(static_cast<char*>(b));
            EXPECT_EQ(x, y) << what;
            if (a[0] != 0x5a || b[0] != 0x5a) { a[1000] = b[1000] = 0; EXPECT_EQ(a.text(), b.text()) << what << " returns " << x; }
        };
        for (const std::string& name : kNames) {
            put(in, name);
            both("GetFileName " + name, [&](char* o) { return original<bool(const char*, char*)>(0x10018080)(in, o); }, [&](char* o) { return get_file_name(in, o); });
            EXPECT_EQ(original<bool(const char*)>(0x1001c820)(in), has_ending(in)) << name;
            EXPECT_EQ(original<uint32_t(addr, const char*)>(0x10017140)(0, in), type_of(in)) << name;
            for (const std::string& path : kNames) {
                const Text folder(path);
                both("AppendToPath " + path + " + " + name, [&](char* o) { return original<bool(const char*, const char*, char*)>(0x10018450)(folder, in, o); }, [&](char* o) { return append_to_path(folder, in, o); });
            }
            for (const uint32_t type : kTypes) {
                const std::string what = " " + name + " as type " + std::to_string(int(type));
                both("RelativeFileName" + what, [&](char* o) { return original<bool(const char*, uint32_t, char*)>(0x10017d20)(in, type, o); }, [&](char* o) { return relative_file_name(in, type, o); });
                for (const bool exists : {false, true})
                    both("ValidateFileName" + what, [&](char* o) { return original<bool(uint32_t, bool, const char*, char*)>(0x100175a0)(type, exists, in, o); }, [&](char* o) { return validate_file_name(type, exists, in, o); });
                for (int32_t folder = -3; folder <= 7; ++folder)
                    both("AbsoluteFileName" + what, [&](char* o) { return original<bool(int32_t, const char*, uint32_t, char*)>(0x10017bf0)(folder, in, type, o); }, [&](char* o) { return absolute_file_name(folder, in, type, o); });
            }
        }
        for (uint32_t type = 0; type < 258; ++type) {
            both("GetIconName", [&](char* o) { return original<bool(uint32_t, char*)>(0x10017510)(type, o); }, [&](char* o) { return get_icon_name(type, o); });
            EXPECT_EQ(original<addr(uint32_t, addr)>(0x10017580)(type, type * 16), set_icon_data(type, type * 16));
            EXPECT_EQ(original<addr(uint32_t)>(0x10017560)(type), get_icon_data(type));
        }
        EXPECT_EQ(original<uint32_t()>(0x100250a0)(), get_first_standard_file_info());
        EXPECT_EQ(original<uint32_t()>(0x10017300)(), get_last_standard_file_info());
        EXPECT_EQ(original<uint32_t()>(0x10017320)(), get_first_custom_file_info());
        EXPECT_EQ(original<uint32_t()>(0x10017340)(), get_last_custom_file_info());
    });
}
TEST_F(Original, FoldersOfTheGame) {
    play([] {
        const Text in, a, b;
        const auto compare_all = [&] {
            for (int32_t type = -4; type <= 8; ++type) {
                put(a, "?"); put(b, "?");
                EXPECT_EQ(original<bool(int32_t, char*)>(0x10016db0)(type, a), get_folder_name(type, b)) << type;
                EXPECT_EQ(a.text(), b.text()) << type;
            }
        };
        compare_all();
        for (int32_t type = -4; type <= 8; ++type)
            for (const char* const name : {"", "C:\\Hooligans\\level", "C:\\Hooligans\\level\\"}) {
                put(in, name);
                EXPECT_EQ(original<bool(int32_t, const char*)>(0x10016f50)(type, in), set_folder_name(type, in)) << type << name;
                compare_all();
            }
        EXPECT_EQ(Settings().text("source", "DEFAULT"), "C:\\Hooligans\\level\\");
        // Listing
        std::ofstream(saves() / "save/new.x13") << "x";
        for (const char* const below : {"", "level", "level\\", "LOGOS", "save", "nothing", "C:"})
            for (const int32_t type : {0, 1, 6}) {
                put(in, below);
                original<bool(int32_t, const char*)>(0x10016f50)(6, put(in, "C:\\Hooligans\\"));
                set_folder_name(6, in);
                put(in, below);
                const addr x = original<addr(int32_t, const char*, char*)>(0x10016770)(type, in, a), y = open_folder(type, in, b);
                ASSERT_EQ(x != 0, y != 0) << below;
                if (!x) continue;
                for (int i = 0; i < 1000; ++i) {
                    ASSERT_EQ(a.text(), b.text()) << below;
                    const bool more = original<bool(addr, char*)>(0x10016ba0)(x, a);
                    ASSERT_EQ(more, read_folder(y, b));
                    if (!more) break;
                }
            }
    });
}

// ---- files ------------------------------------------------------------------------------------------------
TEST_F(Original, Files) {
    play([] {
        std::mt19937 random(1);
        const auto below = [&](uint32_t n) { return uint32_t(random() % n); };
        const Text buffer("", 200'000), a("", 200'000), b("", 200'000), done_a, done_b;
        for (int i = 0; i < 200'000; ++i) buffer[i] = char(random());
        for (int round = 0; round < 60; ++round) {
            const std::string name = round % 3 ? "file" + std::to_string(round % 5) : round % 2 ? "level\\level1.x13" : "missing\\x";
            const Text theirs(round % 3 ? "A" + name : name), ours(round % 3 ? "B" + name : name);
            const uint32_t mode = round % 3 ? below(3) : 0, how = round % 3 ? below(3) : 0;
            const addr x = original<addr(const char*, uint32_t, uint32_t, uint32_t)>(0x1001c990)(theirs, mode, how, 1), y = open_file(ours, mode, how, 1);
            ASSERT_EQ(x != 0, y != 0) << name << " mode " << mode << how;
            for (int step = 0; step < 200 && x; ++step) {
                const uint32_t bytes = below(10) ? below(300) : below(150'000);
                switch (below(5)) {
                case 0: case 1: {
                    std::memset(a, 1, bytes); std::memset(b, 1, bytes);
                    const bool p = original<bool(addr, void*, uint32_t, uint32_t*)>(0x1001cab0)(x, static_cast<char*>(a), bytes, &done_a.as<uint32_t>()), q = read_file(y, static_cast<char*>(b), bytes, &done_b.as<uint32_t>());
                    ASSERT_EQ(p, q);
                    ASSERT_EQ(done_a.as<uint32_t>(), done_b.as<uint32_t>());
                    ASSERT_EQ(std::memcmp(a, b, bytes), 0);
                    break;
                }
                case 2: {
                    if (!mode) break;
                    const bool p = original<bool(addr, const void*, uint32_t, uint32_t*)>(0x1001caf0)(x, static_cast<char*>(buffer), bytes, &done_a.as<uint32_t>()), q = write_file(y, static_cast<char*>(buffer), bytes, &done_b.as<uint32_t>());
                    ASSERT_EQ(p, q);
                    ASSERT_EQ(done_a.as<uint32_t>(), done_b.as<uint32_t>());
                    break;
                }
                case 3: {
                    const uint32_t from = below(3);
                    const int32_t to = from == 0 ? int32_t(below(100'000)) : int32_t(below(2000)) - 1000;
                    if (from && original<int32_t(addr, int32_t, uint32_t)>(0x1001cb20)(x, 0, 1) < 1000) break; // never before the start
                    ASSERT_EQ(original<int32_t(addr, int32_t, uint32_t)>(0x1001cb20)(x, to, from), seek_file(y, to, from)) << from << " " << to;
                    break;
                }
                default: ASSERT_EQ(original<bool(addr)>(0x1001cb40)(x), flush_file(y));
                }
            }
            ASSERT_EQ(original<bool(addr)>(0x1001ca90)(x), close_file(y));
            if (round % 3) { ASSERT_EQ(content(saves() / ("A" + name)), content(saves() / ("B" + name))) << name; }
        }
        const Text a0("Afile1"), b0("Bfile1"), a1("Amoved"), b1("Bmoved"), game("hooligans.x13"), none("none");
        const auto rename = original<bool(const char*, const char*)>(0x10018550);
        const auto remove = original<bool(const char*)>(0x10018530);
        for (int i = 0; i < 2; ++i) { EXPECT_EQ(rename(a0, a1), rename_named_file(b0, b1)); EXPECT_EQ(remove(a1), remove_named_file(b1)); }
        EXPECT_FALSE(remove(game)); EXPECT_FALSE(remove_named_file(game));
        EXPECT_FALSE(rename(game, a1)); EXPECT_FALSE(rename_named_file(game, a1));
        EXPECT_FALSE(remove_named_file(none));
    });
}

// ---- archives ---------------------------------------------------------------------------------------------
struct Archives {                                 // the same calls to both
    port::Original<addr(const char*, bool)> open = original<addr(const char*, bool)>(0x1001a5e0);
    port::Original<addr(const char*)> create = original<addr(const char*)>(0x1001a850);
    port::Original<bool(addr)> close = original<bool(addr)>(0x1001aa00);
    port::Original<addr(addr, const char*, int32_t*, uint32_t*)> lookup = original<addr(addr, const char*, int32_t*, uint32_t*)>(0x1001b170);
    port::Original<addr(addr, const char*, int32_t*)> append = original<addr(addr, const char*, int32_t*)>(0x1001b1e0);
    port::Original<bool(addr, uint32_t)> update = original<bool(addr, uint32_t)>(0x1001b2d0);
    port::Original<bool(addr, const void*, uint32_t, uint32_t*)> write = original<bool(addr, const void*, uint32_t, uint32_t*)>(0x1001caf0);
    port::Original<bool(addr, void*, uint32_t, uint32_t*)> read = original<bool(addr, void*, uint32_t, uint32_t*)>(0x1001cab0);
};
void expect_equal(addr x, Archive* y) {           // everything but the number of the file and addresses
    const Archives o;
    const auto& theirs = guest::ref<Archive>(x);
    ASSERT_EQ(theirs.count, y->count);
    EXPECT_EQ(theirs.flags, y->flags);
    EXPECT_EQ(std::memcmp(&theirs.head, &y->head, sizeof y->head), 0);
    EXPECT_EQ(std::memcmp(theirs.entries.get(), y->entries.get(), y->count * sizeof(Archive::Entry)), 0);
    const Text name, a, b;
    EXPECT_EQ(original<int32_t(addr)>(0x1001b6b0)(x), get_compound_count(y));
    for (int32_t i = -1; i <= int32_t(y->count); i += 1 + int32_t(y->count) / 50) {
        put(a, "?"); put(b, "?");
        ASSERT_EQ(original<uint32_t(addr, int32_t, char*)>(0x1001b720)(x, i, a), get_compound_info(y, i, b));
        ASSERT_EQ(a.text(), b.text());
        for (char* p = a; *p; ++p) *p = upper(*p);
        auto& at_x = a.as<std::array<int32_t, 200>>()[100]; auto& at_y = b.as<std::array<int32_t, 200>>()[100];
        auto& bytes_x = a.as<std::array<uint32_t, 200>>()[101]; auto& bytes_y = b.as<std::array<uint32_t, 200>>()[101];
        at_x = at_y = 7; bytes_x = bytes_y = 7;
        const addr p = o.lookup(x, a, &at_x, &bytes_x), q = lookup_compound(y, a, &at_y, &bytes_y);
        ASSERT_EQ(p != 0, q != 0) << a.text();
        ASSERT_EQ(at_x, at_y);
        ASSERT_EQ(bytes_x, bytes_y);
        if (!p) continue;
        const Text c("", bytes_x + 16), d("", bytes_x + 16);
        ASSERT_EQ(o.read(p, static_cast<char*>(c), bytes_x, &bytes_x), read_file(q, static_cast<char*>(d), bytes_y, &bytes_y));
        ASSERT_EQ(std::memcmp(c, d, bytes_x), 0);
    }
}
TEST_F(Original, ArchivesOfTheGame) {
    play([] {
        const Archives o;
        for (const char* const n : {"hooligans", "Resource.x13", "level\\level1", "MPlevel\\mplevel7", "C:\\Hooligans\\level\\level9", "missing", "intro.m13"}) {
            const Text name(n), a, b;
            const addr x = o.open(name, false);
            Archive* const y = open_compound(name, false);
            ASSERT_EQ(x != 0, y != nullptr) << n;
            if (!x) continue;
            expect_equal(x, y);
            EXPECT_EQ(original<bool(addr, char*)>(0x1001b7b0)(x, a), get_compound_name(y, b));
            EXPECT_EQ(a.text(), b.text());
            EXPECT_EQ(o.append(x, name, &a.as<int32_t>()), 0u);
            EXPECT_EQ(append_compound(y, name, &b.as<int32_t>()), 0u);
            EXPECT_EQ(o.close(x), close_compound(y));
        }
        EXPECT_FALSE(close_compound(nullptr));
    });
}
TEST_F(Original, NewArchives) {
    play([] {
        const Archives o;
        std::mt19937 random(2);
        const Text data("", 70'000), done, at_a, at_b, name;
        for (int i = 0; i < 70'000; ++i) data[i] = char(random());
        const Text a("C:\\Hooligans\\a.x13"), b("C:\\Hooligans\\b.x13"), plain("plain");
        for (int round = 0; round < 6; ++round) {
            const addr x = round % 3 ? o.open(a, true) : o.create(a);
            Archive* const y = round % 3 ? open_compound(b, true) : create_compound(b);
            ASSERT_TRUE(x && y);
            for (int i = 0; i < round * 5; ++i) {
                put(name, (random() % 2 ? "Entry" : "entry") + std::to_string(random() % 40) + (i % 11 ? "" : std::string(random() % 60, 'x')) + ".c13");
                const addr p = o.append(x, name, &at_a.as<int32_t>()), q = append_compound(y, name, &at_b.as<int32_t>());
                ASSERT_EQ(p != 0, q != 0) << name.text();
                if (!p) continue;
                ASSERT_EQ(at_a.as<int32_t>(), at_b.as<int32_t>());
                EXPECT_EQ(o.append(x, plain, &at_a.as<int32_t>()), 0u) << "one is still open";
                EXPECT_EQ(append_compound(y, plain, &at_b.as<int32_t>()), 0u);
                const uint32_t bytes = random() % 4 ? random() % 3000 : random() % 5 ? 0 : 70'000;
                if (bytes) { o.write(p, static_cast<char*>(data), bytes, &done.as<uint32_t>()); write_file(q, static_cast<char*>(data), bytes, &done.as<uint32_t>()); }
                ASSERT_EQ(o.update(x, bytes), update_compound(y, bytes));
                ASSERT_EQ(o.update(x, bytes), update_compound(y, bytes));
            }
            expect_equal(x, y);
            EXPECT_EQ(o.close(x), close_compound(y));
            ASSERT_EQ(content(saves() / "a.x13"), content(saves() / "b.x13")) << round;
        }
        // The original does not add the folder and the ending when it creates one.
        EXPECT_NE(o.create(plain), 0u);
        EXPECT_TRUE(fs::exists(saves() / "plain"));
    });
}

// ---- time -------------------------------------------------------------------------------------------------
TEST_F(Original, Time) {
    play([] {
        const Text clock_a, clock_b, out;
        auto &c = clock_a.as<Clock>(), &d = clock_b.as<Clock>();
        EXPECT_EQ(original<bool(Clock*)>(0x1001b8c0)(&c), get_local_clock(&d));
        const auto seconds = [](const Clock& t) { return ((t.day * 24 + t.hour) * 60 + t.minute) * 60 + t.second; };
        EXPECT_LE(seconds(d) - seconds(c), 1);
        EXPECT_EQ(std::tuple(c.year, c.month, c.weekday), std::tuple(d.year, d.month, d.weekday));
        c = {2002, 6, 17, 1, 23, 59, 58, 999};
        int32_t* const n = &out.as<int32_t>();
        original<void(Clock*, int32_t*, int32_t*)>(0x1001bbb0)(&c, n, n + 1);
        clock_to_stamp(&c, n + 2, n + 3);
        EXPECT_EQ(n[0], n[2]);
        EXPECT_EQ(n[1], n[3]);

        const auto create = original<Timer*(addr, uint32_t, uint32_t)>(0x100165c0);
        Timer *const x = create(0x1234, 12, 1000), *const y = create_timer(0x1234, 12, 1000);
        ASSERT_TRUE(x && y);
        const auto equal = [&] { return std::tuple(x->function, x->times, x->period, x->step, x->running) == std::tuple(y->function, y->times, y->period, y->step, y->running); };
        EXPECT_TRUE(equal());
        EXPECT_EQ(create(1, 1, 1), nullptr);
        EXPECT_EQ(create_timer(1, 1, 1), nullptr);
        original<void(Timer*)>(0x100166e0)(x); start_timer(y);
        EXPECT_EQ(std::memcmp(x, y, sizeof(Timer)), 0);
        original<void(Timer*, uint32_t, uint32_t)>(0x100166b0)(x, 7, 500); set_timer(y, 7, 500);
        original<void(Timer*)>(0x10016720)(x); stop_timer(y);
        EXPECT_EQ(std::memcmp(x, y, sizeof(Timer)), 0);
        original<void(Timer*)>(0x10016650)(x); destroy_timer(y);
        EXPECT_NE(create(1, 1, 1), nullptr);
        EXPECT_NE(create_timer(1, 1, 1), nullptr);
    });
}
} // namespace
