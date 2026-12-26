#include "base/schema.h"
#include "base/object.h"
#include "base/registry.h"
#include "base/stream.h"
#include "image/image.h"
#include <algorithm>
#include <array>
#include <numbers>

namespace hgn::base {
namespace {
struct ClassRow { addr setup, object, table; uint32_t version; const char *name, *base; };
struct PropertyRow {
    addr setup, object, table;
    uint32_t since;
    PropertyType type;
    const char *type_name, *name;
    addr load;
    uint32_t load_slot;
    addr save;
    uint32_t save_slot;
    addr load_member, save_member;
    uint32_t member, part;
};
struct PairRow { addr at, other; };
template <const Library& L> struct Schema;
#include "base/schema_table.inc"

} // namespace
// Original code and ours use the same registry, so its names are the texts in the data of the original module. Each is there once,
// at a multiple of four. Short ones can look like a number: a name comes behind another text.
addr text_of_module(const Library& library, std::string_view text) {
    if (const addr ours = image::text(library.module, text)) return ours;
    const guest::Module& m = *guest::find_module(library.module);
    const std::string_view image(guest::ptr<const char>(m.base), m.size), wanted(text.data(), text.size() + 1);
    for (size_t at = library.texts - m.preferred; (at = image.find(wanted, at)) != image.npos; ++at) {
        if (at % 4 || image[at - 1]) continue;
        const size_t before = image.find_last_not_of('\0', at - 1);
        if (before + 8 >= at && image[before] >= ' ') return m.base + addr(at);
    }
    return 0;
}
namespace {
template <const Library& L, size_t I> void register_class() {
    static constexpr ClassRow row = Schema<L>::classes[I];
    Class* const c = construct_class(L, guest::ptr<Class>(L.at(row.object)));
    c->table = L.at(row.table);
    c->version = row.version;
    c->name.value = text_of_module(L, row.name);
    c->base_name.value = text_of_module(L, row.base);
}
template <const Library& L, size_t I> void register_property() {
    static constexpr PropertyRow row = Schema<L>::properties[I];
    Property* const p = construct_property(L, guest::ptr<Property>(L.at(row.object)));
    p->table = L.at(row.table);
    p->since = row.since;
    p->type = row.type;
    p->type_name.value = text_of_module(L, row.type_name);
    p->name.value = text_of_module(L, row.name);
}
// Both functions of a property ask the object, which knows where the member is. `Part` is the offset of the base class with the member.
template <uint32_t Since, uint32_t Slot, uint32_t Part> bool transfer(Property*, XIIIStream* stream, uint8_t* object) {
    return stream->version < Since || port::virtual_call<bool>(object ? object - Part : nullptr, Slot, stream);
}
template <const Library& L, size_t I, bool Load> bool transfer_member(uint8_t* object, XIIIStream* stream) {
    static constexpr PropertyRow row = Schema<L>::properties[I];
    static const Property* const property = guest::ptr<Property>(L.at(row.object));
    auto* const whole = reinterpret_cast<XIIIObject*>(object + row.part);
    return Load ? load_property(whole, stream, property, object + row.member) : save_property(whole, stream, property, object + row.member);
}
template <const Library& L> void destroy(Object* object) { destruct_object(L, object); }
template <const Library& L> Object* destroy_and_delete(Object* object, uint32_t give_back) {
    destruct_object(L, object);
    if (give_back & 1) guest::free(guest::to_guest(object));
    return object;
}
template <const Library& L, size_t I> Object* destroy_with(Object* object, uint32_t give_back) {
    port::Original<void(Object*)>{L.module, Schema<L>::deleting_with[I].other}(object);
    if (give_back & 1) guest::free(guest::to_guest(object));
    return object;
}
template <const Library& L, size_t I> void set_radians() { // every source file has a variable for this, and none is ever used
    const double value = std::numbers::pi * (1.0 / 180.0);
    std::memcpy(guest::ptr(L.at(Schema<L>::radians[I].other)), &value, sizeof value);
}

template <const Library& L> struct Adder {
    using S = Schema<L>;
    std::vector<port::Binding>& table;
    template <auto Fn, port::Convention C = port::Convention::Thiscall> void add(addr at, const char* name) {
        if (at) table.push_back(port::bind<Fn, C>(L.module, at, name));
    }
    template <class Rows, class Use> static void each(const Rows&, Use use) {
        [&]<size_t... I>(std::index_sequence<I...>) { (use.template operator()<I>(), ...); }(std::make_index_sequence<std::tuple_size_v<Rows>>{});
    }
    void run() {
        using enum port::Convention;
        each(S::classes, [&]<size_t I> { add<&register_class<L, I>, Cdecl>(S::classes[I].setup, "register_class"); });
        each(S::properties, [&]<size_t I> {
            constexpr PropertyRow row = S::properties[I];
            add<&register_property<L, I>, Cdecl>(row.setup, "register_property");
            add<&transfer<row.since, row.load_slot, row.part>>(row.load, "Property::load");
            add<&transfer<row.since, row.save_slot, row.part>>(row.save, "Property::save");
            if constexpr (row.load_member != 0) add<&transfer_member<L, I, true>>(row.load_member, "load_member");
            if constexpr (row.save_member != 0) add<&transfer_member<L, I, false>>(row.save_member, "save_member");
        });
        for (const addr at : S::destructors) add<&destroy<L>>(at, "destructor");
        for (const addr at : S::deleting) add<&destroy_and_delete<L>>(at, "deleting_destructor");
        each(S::deleting_with, [&]<size_t I> { add<&destroy_with<L, I>>(S::deleting_with[I].at, "deleting_destructor"); });
        each(S::radians, [&]<size_t I> { add<&set_radians<L, I>, Cdecl>(S::radians[I].at, "set_radians"); });
    }
};
// In the order of the original, which is that of the addresses: a property belongs to the class that was registered last.
template <const Library& L> void register_in_order() {
    using S = Schema<L>;
    std::vector<std::pair<addr, void (*)()>> all;
    Adder<L>::each(S::classes, [&]<size_t I> { all.emplace_back(S::classes[I].setup, &register_class<L, I>); });
    Adder<L>::each(S::properties, [&]<size_t I> { all.emplace_back(S::properties[I].setup, &register_property<L, I>); });
    std::ranges::sort(all);
    for (const auto& [at, add] : all) add();
}
} // namespace
void register_all(const Library& library) { &library == &kProgram ? register_in_order<kProgram>() : register_in_order<kLogic>(); }
void add_schema(std::vector<port::Binding>& table) {
    Adder<kProgram>{table}.run();
    Adder<kLogic>{table}.run();
    Adder<kPlatform>{table}.run();
}
} // namespace hgn::base
