#include "compare/check.h"
// The modules that we build in memory, beside the original files: every described table, class, export and import, and the class registry.
#include "base/library.h"
#include "base/registry.h"
#include "base/rtti.h"
#include "base/schema.h"
#include "image/bindings.h"
#include "image/image.h"
#include "logic/bindings.h"
#include "logic/classes.h"
#include "match/bindings.h"
#include "opponents/bindings.h"
#include "play/bindings.h"
#include "screens/bindings.h"
#include "platform/program.h"
#include "triggers/bindings.h"
#include "ui/bindings.h"
#include "base/bindings.h"
#include "compare/machine.h"
#include "runtime/sync.h"
#include "compare/win32/host.h"
#include <cstdlib>
#include <algorithm>
#include <format>
#include <functional>
#include <gtest/gtest.h>
#include <set>
#include <utility>

namespace hgn::image {
namespace {
class NoHost final : public win32::Host {
    void present(const win32::Frame&) override {}
    void set_cursor(uint32_t) override {}
    void warp_mouse(int, int) override {}
    int message_box(std::string_view, std::string_view, uint32_t) override { return 1; }
};
struct Locator { uint32_t zero; uint32_t offset, constructor_offset; addr type, hierarchy; };
struct Hierarchy { uint32_t zero, kind, count; addr bases; };
struct Part { addr type; uint32_t bases, offset, virtual_table, virtual_offset, flags; };

// The class of a table with all its bases, as text.
std::string classes_of(addr table) {
    const Locator& l = guest::ref<Locator>(guest::ref<addr>(table - 4));
    const Hierarchy& h = guest::ref<Hierarchy>(l.hierarchy);
    std::string all = std::format("{} at {}, kind {}:", guest::ptr<char>(l.type + 8), l.offset, h.kind);
    for (uint32_t i = 0; i < h.count; ++i) {
        const Part& p = guest::ref<Part>(guest::ptr<addr>(h.bases)[i]);
        all += std::format(" {}+{}/{}", guest::ptr<char>(p.type + 8), p.offset, p.bases);
    }
    return all;
}
// The registry with addresses relative to the module.
std::string registry_of(addr base, const Description& d, const base::Library& library) {
    const auto place = [&](addr a) { return a ? a - base + d.preferred : 0; };
    std::string all;
    for (const base::Class* c = guest::ref<port::Ptr<base::Class>>(library.first_class - d.preferred + base).get(); c; c = c->next.get()) {
        all += std::format("{:x} {:x} {:x} {} {}\n", place(guest::to_guest(c)), place(c->table), c->version, c->name.get(), c->base_name ? c->base_name.get() : "-");
        for (const base::Property* p = c->first_property.get(); p; p = p->next.get())
            all += std::format("  {:x} {:x} {:x} {} {} {}\n", place(guest::to_guest(p)), place(p->table), p->since, uint32_t(p->type) & 0xff, p->type_name.get(), p->name.get());
    }
    return all;
}
void on_guest(std::function<void()> body) {
    static std::function<void()> now;
    now = std::move(body);
    static const addr entry = guest::stdcall_thunk<+[](uint32_t) -> uint32_t { now(); return 0; }>("test body");
    const uint32_t threads[] = {guest::create_thread(entry, 0, 0x100000, false, nullptr)};
    ASSERT_EQ(guest::wait_objects(threads, false, 60000), 0u);
}

struct Module { const Description& what; const base::Library& library; const char* file; };
class Image : public testing::TestWithParam<int> {};
// Everything that we build, beside the original file.
TEST_P(Image, IsLikeTheOriginal) {
    const char* const dir = std::getenv("HGN_GAME_DIR");
    if (!dir) GTEST_SKIP() << "HGN_GAME_DIR is not set";
    const Module m = GetParam() ? Module{kHooligans, base::kProgram, "Hooligans.exe"} : Module{kLogix, base::kLogic, "Logix.dll"};
    static NoHost host;
    guest::use_machine_code();
    guest::install_signal_handlers();
    win32::Options options;
    options.game_dir = dir;
    win32::install(options, host);
    platform::provide_exports();
    std::string error;
    if (m.what.is_program) { ASSERT_TRUE(guest::load_module(std::filesystem::path(dir) / "Logix.dll", true, error)) << error; }
    const std::filesystem::path path = std::filesystem::path(dir) / m.file;
    const auto file = guest::load_module(path, !m.what.is_program, error);
    ASSERT_TRUE(file) << error;
    const addr there = file->base;
    const std::string name = m.what.module;
    const_cast<guest::Module*>(guest::find_module(name))->name = "original";
    Description description = m.what;
    description.is_program = false;               // beside the original it is somewhere else
    ASSERT_TRUE(build(description, 0, error)) << error;
    read_player_texts(description, dir);
    const addr here = guest::find_module(name)->base;
    ASSERT_NE(here, there);

    const auto word = [&](addr base, addr at) { return guest::ref<uint32_t>(at - description.preferred + base); };
    const auto text = [&](addr base, addr at) { return std::string(guest::ptr<char>(at - description.preferred + base)); };
    for (const Table& t : description.tables) {
        for (uint32_t i = 0; i < t.slots; ++i) EXPECT_EQ(word(here, t.at + i * 4) - here, word(there, t.at + i * 4) - there) << t.type << " slot " << i;
        EXPECT_EQ(classes_of(t.at - description.preferred + here), classes_of(t.at - description.preferred + there));
    }
    for (const ShortTable& t : description.short_tables)
        for (uint32_t i = 0; i < t.functions.size(); ++i) EXPECT_EQ(word(here, t.at + i * 4) - here, word(there, t.at + i * 4) - there) << std::hex << t.at;
    for (const Import& i : description.imports) EXPECT_EQ(word(here, i.at), word(there, i.at)) << i.name;
    for (const Export& e : description.exports) EXPECT_EQ(e.at - description.preferred, guest::module_export(*guest::find_module("original"), e.name) - there) << e.name;
    // Some constants lie in gaps in the network session. Restore the pre-startup bytes for the
    // variable comparison, then run each installed function separately against the original.
    const auto constant = [&](addr base, const DoubleInitializer& initializer) -> double& {
        return guest::ref<double>(base + initializer.at - description.preferred);
    };
    for (const auto& initializer : description.double_initializers)
        EXPECT_EQ(std::exchange(constant(here, initializer), 0.0), initializer.value) << std::hex << initializer.at;
    for (const Variable& v : description.variables)
        for (addr a = v.at; a < v.at + v.bytes; ++a) EXPECT_EQ(guest::ref<uint8_t>(a - description.preferred + here), guest::ref<uint8_t>(a - description.preferred + there)) << v.name << std::hex << " at " << a;
    for (const Name& n : description.names) EXPECT_EQ(text(here, n.at), text(there, n.at));
    for (const Row& row : description.rows) {
        const std::string_view columns = row.columns;
        addr at = row.at;
        for (size_t i = 0; i < row.values.size(); ++i) {
            const uint32_t bytes = !columns.empty() && columns[i % columns.size()] == 'b' ? 1 : 4;
            EXPECT_EQ(std::memcmp(guest::ptr(at - description.preferred + here), guest::ptr(at - description.preferred + there), bytes), 0) << row.use << ", value " << i;
            at += bytes;
        }
    }
    for (const PlayerTexts& t : description.player_texts) for (const addr at : t.places) EXPECT_EQ(text(here, at), text(there, at)) << t.use;

    std::string registered;
    on_guest([&] {                                // the start code of the original, without any function of ours
        if (!m.what.is_program) guest::call(file->entry, {there, 1, 0});
        else {
            auto pending = description.double_initializers;
            for (addr list = 0x528004; const addr start = guest::ref<addr>(list); list += 4) {
                guest::call(start);
                if (!pending.empty() && start == pending.front().entry) {
                    EXPECT_EQ(constant(there, pending.front()), pending.front().value) << std::hex << start;
                    pending = pending.subspan(1);
                }
            }
            EXPECT_TRUE(pending.empty());
        }
        registered = registry_of(there, description, m.library);
    });
    ASSERT_GT(registered.size(), 10000u);

    for (const auto table : {bindings(), base::bindings(), logic::bindings(), triggers::bindings(), ui::bindings(), screens::bindings(), opponents::bindings(), match::bindings(), play::bindings(), play::message_bindings()}) {
        std::vector<port::Binding> ours;
        std::copy_if(table.begin(), table.end(), std::back_inserter(ours), [&](const port::Binding& b) { return b.module == std::string_view(name); });
        port::install(ours, port::Mode::Native);
    }
    // Every function that a table or an export names is connected to one of ours; only the place of functions that a class leaves open is not.
    std::set<addr> open;
    const auto look = [&](addr function) { if (guest::ref<uint8_t>(function - description.preferred + here) != 0xe9) open.insert(function); };
    for (const Table& t : description.tables) for (const Slot& s : t.own) look(s.function);
    for (const ShortTable& t : description.short_tables) for (const addr f : t.functions) look(f);
    for (const Export& e : description.exports) look(e.at);
    EXPECT_EQ(open, std::set<addr>{m.what.is_program ? 0x49e370u : 0x1006a220u});
    std::string ours;
    on_guest([&] {
        for (const auto& initializer : description.double_initializers) {
            EXPECT_EQ(constant(here, initializer), 0.0);
            // The relocated native image is data, not executable memory. Use the native handler.
            const auto entry = std::ranges::find(bindings(), initializer.entry, &port::Binding::at);
            ASSERT_NE(entry, bindings().end());
            guest::Regs registers{};
            guest::Call call{registers, nullptr, entry->name};
            entry->run(call);
            EXPECT_EQ(constant(here, initializer), constant(there, initializer)) << std::hex << initializer.entry;
        }
        base::register_all(m.library);
        if (!m.what.is_program) triggers::open_editor_lists();
        ours = registry_of(here, description, m.library);
    });
    EXPECT_EQ(ours, registered);
}
INSTANTIATE_TEST_SUITE_P(Modules, Image, testing::Values(0, 1), [](const auto& p) { return std::string(p.param ? "Hooligans" : "Logix"); });
} // namespace
} // namespace hgn::image
