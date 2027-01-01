#include "image/image.h"
#include "core/log.h"
#include "image/player_texts.h"
#include "runtime/internal.h"
#include <algorithm>
#include <cstdlib>
#include <format>
#include <fstream>
#include <map>
#include <mutex>
#include <vector>

namespace hgn::image {
namespace {
constexpr uint8_t kNoFunction = 0xcc;

struct Built {
    const Description* what;
    addr base;
    addr next;                                    // in the free part
    std::map<std::string, addr, std::less<>> texts;
    addr at(addr preferred) const { return preferred - what->preferred + base; }
};
std::map<std::string, Built, std::less<>> g_built;
std::mutex g_mutex;                               // texts: classes can be registered while another thread asks

void put(Built& b, addr at, uint32_t value) { guest::ref<uint32_t>(b.at(at)) = value; }

// ---- the free part: type information and names ----------------------------------------------------------
addr take(Built& b, uint32_t bytes) {
    const addr at = b.next;
    b.next += (bytes + 3) & ~3u;
    if (b.next > b.at(b.what->end)) { log::error(log::Cat::Compat, "{}: no room left for names", b.what->module); std::abort(); }
    return at;
}
addr words(Built& b, std::initializer_list<uint32_t> values) {
    const addr at = take(b, uint32_t(values.size()) * 4);
    std::copy(values.begin(), values.end(), guest::ptr<uint32_t>(at));
    return at;
}
struct Part { addr name; uint32_t bases, offset; bool is_virtual; };
struct Class { std::vector<Part> parts; addr hierarchy; bool several, has_virtual; }; // itself, then each base followed by its own bases
struct Types {
    Built& b;
    std::map<std::string_view, Class> classes;
    addr decorated(std::string_view name) {
        const std::string whole = name.starts_with('.') ? std::string(name) : ".?AV" + std::string(name) + "@@";
        const addr at = take(b, 8 + uint32_t(whole.size()) + 1); // type_info: its table, the readable name (made on demand), the name
        std::memcpy(guest::ptr(at + 8), whole.c_str(), whole.size() + 1);
        return at;
    }
    void add(const Type& t) {
        Class c{{{decorated(t.name), 0, 0, false}}, 0, t.bases.size() > 1, false};
        for (const Base& base : t.bases) {
            const Class& of_base = classes.at(base.name);
            c.several |= of_base.several;         // of all classes that it inherits from
            c.has_virtual |= of_base.has_virtual || base.is_virtual;
            for (Part p : of_base.parts) {
                if (!p.is_virtual) p.offset += base.offset;
                p.is_virtual |= base.is_virtual;
                c.parts.push_back(p);
            }
        }
        c.parts[0].bases = uint32_t(c.parts.size()) - 1;
        std::vector<addr> rows;
        for (const Part& p : c.parts) rows.push_back(p.is_virtual ? words(b, {p.name, p.bases, 0, 0, 4, 16}) : words(b, {p.name, p.bases, p.offset, ~0u, 0, 0})); // virtual: the second word of the table at 0
        const addr array = take(b, uint32_t(rows.size()) * 4);
        std::ranges::copy(rows, guest::ptr<addr>(array));
        bool twice = false;                       // the same base in two places
        for (size_t i = 0; i < c.parts.size(); ++i) for (size_t k = 0; k < i; ++k) twice |= c.parts[i].name == c.parts[k].name && !c.parts[i].is_virtual;
        const uint32_t kind = !c.several ? 0 : 1 | (c.has_virtual ? 2 : 0) | (twice ? 4 : 0);
        c.hierarchy = words(b, {0, kind, uint32_t(rows.size()), array});
        classes.emplace(t.name, std::move(c));
    }
    addr locator(const Table& t) {
        const Class& c = classes.at(t.type);
        return words(b, {0, t.offset, 0, c.parts[0].name, c.hierarchy});
    }
};

} // namespace

bool build(const Description& d, addr start, std::string& error) {
    const uint32_t size = d.end - d.preferred;
    Built b{.what = &d, .base = d.is_program ? guest::reserve_program(d.preferred, size) : guest::alloc_pages(size, false, d.preferred), .next = 0, .texts = {}};
    if (!b.base && !d.is_program) b.base = guest::alloc_pages(size);
    if (!b.base) { error = std::format("no memory for {}", d.module); return false; }
    b.next = b.at(d.free);
    std::memset(guest::ptr(b.base), kNoFunction, d.code_end - d.preferred);

    Types types{b, {}};
    for (const Type& t : d.types) types.add(t);
    for (const Table& t : d.tables) {
        put(b, t.at - 4, types.locator(t));
        for (uint32_t i = 0; i < t.slots; ++i) put(b, t.at + i * 4, 0);
        if (t.like) {
            const auto other = std::ranges::find(d.tables, t.like, &Table::at);
            std::memcpy(guest::ptr(b.at(t.at)), guest::ptr(b.at(t.like)), other->slots * 4);
        }
        for (const Slot& s : t.own) put(b, t.at + s.slot * 4, b.at(s.function));
    }
    for (const ShortTable& t : d.short_tables) for (addr at = t.at; const addr f : t.functions) { put(b, at, b.at(f)); at += 4; }
    for (const Variable& v : d.variables) if (v.start) put(b, v.at, v.start);
    for (const Name& n : d.names) {
        std::strcpy(guest::ptr<char>(b.at(n.at)), n.text);
    }
    for (const Row& row : d.rows) {
        const std::string_view columns = row.columns;
        addr at = row.at;
        size_t i = 0;
        for (const int64_t v : row.values) {
            const uint32_t bytes = !columns.empty() && columns[i++ % columns.size()] == 'b' ? 1 : 4;
            const uint32_t word = uint32_t(v);
            std::memcpy(guest::ptr(b.at(at)), &word, bytes);
            at += bytes;
        }
    }
    for (const Import& i : d.imports) {
        const addr target = guest::find_export(i.module, i.name);
        if (!target) { error = std::format("{}: nothing provides {} of {}", d.module, i.name, i.module); return false; }
        put(b, i.at, target);
    }
    for (const Export& e : d.exports) guest::export_symbol(d.module, e.name, b.at(e.at));
    for (const DoubleInitializer& initializer : d.double_initializers) initializer.run(b.base - d.preferred);
    guest::add_module({.name = d.module, .path = d.module, .base = b.base, .preferred = d.preferred, .size = size, .entry = start}, d.is_program);
    Built& kept = g_built.insert_or_assign(d.module, std::move(b)).first->second;
    log::info(log::Cat::Compat, "built {} at {:#x}: {} classes, {} tables, {} KiB of names", d.module, kept.base, d.types.size(), d.tables.size() + d.short_tables.size(), (kept.next - kept.at(d.free)) / 1024);
    return true;
}
bool is_built(std::string_view module) { return g_built.contains(module); }
void read_player_texts(const Description& d, const std::filesystem::path& game_dir) {
    Built& b = g_built.at(d.module);
    for (const auto& [at, words] : find_player_words(d, game_dir)) {
        std::memcpy(guest::ptr(b.at(at)), words.c_str(), words.size() + 1);
        if (!words.empty()) continue;
        for (const Row& row : d.rows) {           // tables have no text there
            if (*row.columns) continue;
            addr entry = row.at;
            for (const int64_t v : row.values) {
                if (addr(v) == at) guest::ref<addr>(b.at(entry)) = 0;
                entry += 4;
            }
        }
    }
}
addr text(std::string_view module, std::string_view wanted) {
    const auto it = g_built.find(module);
    if (it == g_built.end()) return 0;
    std::lock_guard lock(g_mutex);
    Built& b = it->second;
    if (const auto found = b.texts.find(wanted); found != b.texts.end()) return found->second;
    const addr at = take(b, uint32_t(wanted.size()) + 1);
    std::memcpy(guest::ptr(at), wanted.data(), wanted.size());
    return b.texts.emplace(wanted, at).first->second;
}
} // namespace hgn::image
