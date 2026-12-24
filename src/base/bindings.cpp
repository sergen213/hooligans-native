// Where the functions of this module sit in the original files. The compiler put a copy of the library into each of them.
#include "base/bindings.h"
#include "base/array.h"
#include "base/debug.h"
#include "base/list.h"
#include "base/objects.h"
#include "base/random.h"
#include "base/schema.h"
#include "base/stream.h"
#include <array>
#include <bit>
#include <initializer_list>
#include <vector>

namespace hgn::base {
namespace {
using enum port::Convention;
using Table = std::vector<port::Binding>;
struct Places {
    const char* module;
    std::vector<addr> at;
    Places(const char* m, std::same_as<int> auto... a) : module(m), at{addr(a)...} {}
};

// Member functions and functions that need to know the copy of the library, as plain functions with the parameters of the original.
template <class...> inline constexpr bool kTakesLibrary = false;
template <class First, class... A> inline constexpr bool kTakesLibrary<First, A...> = std::is_same_v<First, const Library&>;
template <auto Fn, const Library& L> struct Plain;
template <class R, class... A, R (*Fn)(A...), const Library& L> requires (!kTakesLibrary<A...>) struct Plain<Fn, L> { static R run(A... a) { return Fn(a...); } };
template <class R, class T, class... A, R (T::*Fn)(A...), const Library& L> struct Plain<Fn, L> { static R run(T* self, A... a) { return (self->*Fn)(a...); } };
template <class R, class T, class... A, R (T::*Fn)(A...) const, const Library& L> struct Plain<Fn, L> { static R run(T* self, A... a) { return (self->*Fn)(a...); } };
template <class R, class... A, R (*Fn)(const Library&, A...), const Library& L> struct Plain<Fn, L> { static R run(A... a) { return Fn(L, a...); } };
template <auto Fn, port::Convention C = Thiscall> void add(Table& table, const char* name, std::initializer_list<Places> places) {
    for (const Places& p : places)
        for (const addr at : p.at) {
            const std::string_view module = p.module;
            if (module == "hooligans") table.push_back(port::bind<&Plain<Fn, kProgram>::run, C>(p.module, at, name));
            else if (module == "logix") table.push_back(port::bind<&Plain<Fn, kLogic>::run, C>(p.module, at, name));
            else table.push_back(port::bind<&Plain<Fn, kPlatform>::run, C>(p.module, at, name));
        }
}

// The original passes the addresses of three members beside the object.
bool resize(Array* a, void*, void*, void*, int32_t wanted, int32_t, int32_t size) { return a->resize(wanted, size); }
bool reserve(Array* a, void*, void*, void*, int32_t wanted, int32_t, int32_t size) { return a->reserve(wanted, size); }
bool insert(Array* a, void*, void*, void*, int32_t first, int32_t n, int32_t, int32_t size) { return a->insert(first, n, size); }
bool remove(Array* a, void*, void*, void*, int32_t first, int32_t n, int32_t, int32_t size) { return a->remove(first, n, size); }
bool grow_pointers(Array* a, int32_t by) { return a->resize(a->count + by, 4); }
bool reserve_pointers(Array* a, int32_t wanted) { return a->reserve(wanted, 4); }
bool find_sorted(Array* a, const void* wanted, const void* table, int32_t n, int32_t size, int32_t* index) { return a->find_sorted(&Array::compare, wanted, table, n, size, index); }
bool find_sorted_key(Array* a, const void* wanted, const void* table, int32_t n, int32_t size, int32_t* index) { return a->find_sorted(&Array::compare_key, wanted, table, n, size, index); }
addr reallocate_block(addr* block, uint32_t bytes) { return reallocate(block, bytes) ? *block : 0; }
void release_block(addr* block) { release(block); }
int bit_width(uint32_t value) { return std::bit_width(value); }
bool debug_enabled() { return debug_mode(); }

Text* construct_text(Text* t) { t->construct(); return t; }
Text* copy_text(Text* t, const Text* other) { t->construct(); return t->assign(*other); }
Text* text_from(Text* t, const char* chars) { t->construct(); return t->assign(chars); }
Text* cleared_text(Text* t) { t->clear(); return t; }
Text* assign_text(Text* t, const Text* other) { return t->assign(*other); }
Text* assign_chars(Text* t, const char* chars) { return t->assign(chars); }
int compare_texts(const Text* t, const Text* other) { return compare_text(t->data.get(), other->data.get()); }
Block* cleared_block(Block* b) { b->clear(); return b; }

template <class T, auto Construct> T* create(const Library& library) {
    T* const object = guest::ptr<T>(allocate(sizeof(T)));
    return object ? Construct(library, object) : nullptr;
}
Node* create_data_node(const Library& library, List*) { return create<DataNode, &construct_data_node>(library); }
XIIINode* create_xiii_node(const Library& library) { return create<XIIINode, &construct_xiii_node>(library); }
XIIIList* create_xiii_list(const Library& library) { return create<XIIIList, &construct_xiii_list>(library); }

bool read_plain_text(XIIIStream* s, port::Ptr<char>* text) { return s->read_text(text); }
bool read_counted_text(XIIIStream* s, Text* text) { return s->read_text(text); }
bool read_byte(XIIIStream* s, void* value) { return s->read(value, 1); }
bool read_four_bytes(XIIIStream* s, void* value) { return s->read(value, 4); }
bool read_single(XIIIStream* s, void* value) { std::memset(value, 0, 4); return s->read(value, 4); }
bool read_double(XIIIStream* s, void* value) { std::memset(value, 0, 8); return s->read(value, 8); }
bool read_object_from(const Library& library, XIIIStream* s, port::Ptr<XIIIObject>* object) { return read_object(library, s, object); }
bool write_object_to(const Library& library, XIIIStream* s, const port::Ptr<XIIIObject>* object) { return write_object(library, s, object); }
bool write_block(XIIIStream* s, const Block* block) { return s->write_block(*block); }
bool write_plain_text(XIIIStream* s, const port::Ptr<char>* text) { return s->write_text(text ? text->get() : nullptr); }
bool write_counted_text(XIIIStream* s, const Text* text) { return s->write_text(*text); }
bool write_byte_at(XIIIStream* s, const uint8_t* value) { return s->write_byte(*value); }
bool write_short_at(XIIIStream* s, const uint16_t* value) { return s->write_short(*value); }
bool write_integer_at(XIIIStream* s, const uint32_t* value) { return s->write_integer(*value); }
template <class T> bool write_as_it_is(XIIIStream* s, T value) {
    port::Temporary<std::array<uint32_t, sizeof(T) / 4>> room;
    std::memcpy(&*room, &value, sizeof value);
    return s->write(&*room, sizeof value);
}
bool write_single(XIIIStream* s, uint32_t bits) { return write_as_it_is(s, bits); }
bool write_double(XIIIStream* s, uint64_t bits) { return write_as_it_is(s, bits); }
bool write_four_bytes(XIIIStream* s, const void* value) { return s->write(value, 4); }
addr fetch_handle(XIIIFileStream* s) { s->get_handle(); return s->handle; }

XIIIObjects* create_objects(const Library& library) {
    const auto object = guest::ptr<XIIIObjects>(allocate(sizeof(XIIIObjects)));
    return object ? construct_objects(library, object, true) : nullptr;
}
int compare_places(const addr* a, const addr* b) { return int32_t(*a - *b) >> 3; } // set for a moment by the constructor of XIIIObjects

void seed_random_by_clock() { Random(kProgram).seed(port::Original<uint32_t()>{"xiiigame", 0x1001b850, Cdecl}()); }
uint32_t seed_random(const Library& library, uint32_t value) { return Random(library).seed(value); }
uint32_t random_state(const Library& library) { return Random(library).state(); }
int32_t random_up_to(const Library& library, int32_t last) { return Random(library).up_to(last); }
int32_t random_between(const Library& library, int32_t first, int32_t last) { return Random(library).between(first, last); }
int32_t random_around_middle(const Library& library, int32_t first, int32_t last) { return Random(library).around_middle(first, last); }
double random_fraction(const Library& library) { return Random(library).fraction(); }

// Functions with a format and any number of arguments behind it.
template <int First> std::string formatted(const guest::Call& c) { return format_text(guest::ptr<const char>(c.args[First]), c.args + First + 1); }
void print_debug(guest::Call& c) { if (debug_mode()) write_debug_text(formatted<0>(c)); }
void print_error(guest::Call& c) { write_error_text(formatted<0>(c)); }
void print_to_stream(guest::Call& c) { c.r.eax = guest::ref<XIIIStream>(c.args[0]).write_chars(formatted<1>(c).c_str(), false); }
constexpr port::Binding open_ended(const char* module, addr at, const char* name, guest::Handler run, port::Result result) { return {module, at, name, run, Cdecl, result, 16}; }

// Functions of the C library. Each file has a pool of its own for small blocks: one heap for all of them instead.
addr heap_alloc(uint32_t n) { return guest::alloc((size_t(n) + 15) & ~size_t(15), false); }
addr heap_calloc(uint32_t n, uint32_t size) { return guest::alloc(size_t(n) * size, true); }
addr heap_realloc(addr p, uint32_t n) {
    if (p && !n) { guest::free(p); return 0; }
    return guest::realloc(p, (size_t(n) + 15) & ~size_t(15), false);
}
void heap_free(addr p) { guest::free(p); }
uint32_t heap_size(addr p) { return uint32_t(guest::alloc_size(p)); }

constexpr port::Binding kLibrary[] = {
    port::bind_library<&heap_alloc>("hooligans", 0x49da00, "heap_alloc"),
    port::bind_library<&heap_alloc>("logix", 0x1006a510, "heap_alloc"),
    port::bind_library<&heap_alloc>("xiiiconnection", 0x10004bf0, "heap_alloc"),
    port::bind_library<&heap_alloc>("xiiigame", 0x10020310, "heap_alloc"),
    port::bind_library<&heap_calloc>("hooligans", 0x4acb80, "heap_calloc"),
    port::bind_library<&heap_calloc>("logix", 0x100773f0, "heap_calloc"),
    port::bind_library<&heap_calloc>("xiiiconnection", 0x10007b80, "heap_calloc"),
    port::bind_library<&heap_calloc>("xiiigame", 0x1002d5e0, "heap_calloc"),
    port::bind_library<&heap_realloc>("hooligans", 0x49f1d0, "heap_realloc"),
    port::bind_library<&heap_realloc>("logix", 0x1006ae90, "heap_realloc"),
    port::bind_library<&heap_realloc>("xiiigame", 0x10020f40, "heap_realloc"),
    port::bind_library<&heap_free>("hooligans", 0x49d8d0, "heap_free"),
    port::bind_library<&heap_free>("logix", 0x1006ae20, "heap_free"),
    port::bind_library<&heap_free>("xiiiconnection", 0x10003790, "heap_free"),
    port::bind_library<&heap_free>("xiiigame", 0x10020380, "heap_free"),
    port::bind_library<&heap_size>("hooligans", 0x4abf70, "heap_size"),
    port::bind_library<&heap_size>("logix", 0x1006e590, "heap_size"),
    port::bind_library<&readable_name, Thiscall>("hooligans", 0x49eb20, "type_info::name"),
    port::bind_library<&readable_name, Thiscall>("logix", 0x1006a9b0, "type_info::name"),
    port::bind_library<&readable_name, Thiscall>("xiiigame", 0x10021d40, "type_info::name"),
};

Table make_table() {
    Table table(std::begin(kLibrary), std::end(kLibrary));
    table.push_back(open_ended("hooligans", 0x4486d0, "print_debug", &print_debug, port::Result::None));
    table.push_back(open_ended("logix", 0x1005efc0, "print_debug", &print_debug, port::Result::None));
    table.push_back(open_ended("xiiigame", 0x1001cbd0, "print_debug", &print_debug, port::Result::None));
    table.push_back(open_ended("xiiiconnection", 0x100030c0, "print_debug", &print_debug, port::Result::None));
    table.push_back(open_ended("hooligans", 0x448720, "print_error", &print_error, port::Result::None));
    table.push_back(open_ended("xiiigame", 0x1001cc20, "print_error", &print_error, port::Result::None));
    table.push_back(open_ended("hooligans", 0x455a90, "XIIIStream::print", &print_to_stream, port::Result::Byte));
    // ---- table ----
    // memory and arrays
    add<&resize>(table, "Array::resize", {{"hooligans", 0x448430}, {"logix", 0x1005ed20}});
    add<&reserve>(table, "Array::reserve", {{"hooligans", 0x448240}, {"logix", 0x1005eb30}});
    add<&remove>(table, "Array::remove", {{"hooligans", 0x4485c0}, {"logix", 0x1005eeb0}});
    add<&insert>(table, "Array::insert", {{"hooligans", 0x448500}, {"logix", 0x1005edf0}});
    add<&grow_pointers>(table, "Array::grow_pointers", {{"hooligans", 0x47bec0}, {"logix", 0x10008900}});
    add<&reserve_pointers>(table, "Array::reserve_pointers", {{"hooligans", 0x436a30}, {"logix", 0x1001a5e0}});
    add<&find_sorted>(table, "Array::find_sorted", {{"hooligans", 0x447f70}, {"logix", 0x1005e9a0}});
    add<&find_sorted_key>(table, "Array::find_sorted_key", {{"hooligans", 0x448100}});
    add<&Array::find>(table, "Array::find", {{"hooligans", 0x448070}, {"logix", 0x1005eaa0}});
    add<&Array::sort>(table, "Array::sort", {{"hooligans", 0x448200}});
    add<&destroy_object_element, Cdecl>(table, "destroy_object_element", {{"hooligans", 0x447e80}, {"logix", 0x1005e8b0}});
    add<&clear_text_element, Cdecl>(table, "clear_text_element", {{"hooligans", 0x447eb0}, {"logix", 0x1005e8e0}});
    add<&compare_object_elements, Cdecl>(table, "compare_object_elements", {{"hooligans", 0x447ee0}, {"logix", 0x1005e910}});
    add<&compare_text_elements, Cdecl>(table, "compare_text_elements", {{"hooligans", 0x447f10}, {"logix", 0x1005e940}});
    add<&compare_key_with_object, Cdecl>(table, "compare_key_with_object", {{"hooligans", 0x447f40}, {"logix", 0x1005e970}});
    add<&reallocate_block, Cdecl>(table, "reallocate", {{"hooligans", 0x44a6d0}, {"logix", 0x1005f070}});
    add<&release_block, Cdecl>(table, "release", {{"hooligans", 0x44a7d0}, {"logix", 0x1005f170}, {"xiiigame", 0x1001cdc0}});
    add<&replace_block, Cdecl>(table, "replace_block", {{"hooligans", 0x44a690}, {"logix", 0x1005f030}, {"xiiigame", 0x1001ccc0}});
    // text
    add<&set_text, Cdecl>(table, "set_text", {{"hooligans", 0x44a750}, {"logix", 0x1005f0f0}, {"xiiigame", 0x1001cd40}});
    add<&reserve_text, Cdecl>(table, "reserve_text", {{"hooligans", 0x44a710}, {"logix", 0x1005f0b0}, {"xiiigame", 0x1001cd00}});
    add<&compare_text, Cdecl>(table, "compare_text", {{"hooligans", 0x44a7f0}, {"logix", 0x1005f190}, {"xiiigame", 0x1001cde0}});
    add<&make_upper, Cdecl>(table, "make_upper", {{"hooligans", 0x44a850}, {"xiiigame", 0x1001ce70}});
    add<&make_lower, Cdecl>(table, "make_lower", {{"xiiigame", 0x1001ce40}});
    add<&bit_width, Cdecl>(table, "bit_width", {{"hooligans", 0x44a880}, {"xiiigame", 0x1001cea0}});
    add<&construct_text>(table, "Text::Text", {{"hooligans", 0x447b30}, {"logix", 0x1005e580}});
    add<&copy_text>(table, "Text::Text(Text)", {{"hooligans", 0x447b40}});
    add<&text_from>(table, "Text::Text(char)", {{"hooligans", 0x447bb0}, {"logix", 0x1005e590}});
    add<&Text::clear>(table, "Text::~Text", {{"hooligans", 0x447c20}, {"logix", 0x1005e600}});
    add<&cleared_text>(table, "Text::clear", {{"hooligans", 0x447c40}, {"logix", 0x1005e620}});
    add<&Text::resize>(table, "Text::resize", {{"hooligans", 0x447c60}, {"logix", 0x1005e640}});
    add<&assign_text>(table, "Text::operator=(Text)", {{"hooligans", 0x447d30}, {"logix", 0x1005e710}});
    add<&assign_chars>(table, "Text::operator=(char)", {{"hooligans", 0x447da0}, {"logix", 0x1005e780}});
    add<&Text::append>(table, "Text::append", {{"logix", 0x1005e7e0}});
    add<&compare_texts>(table, "Text::compare", {{"hooligans", 0x447e00}, {"logix", 0x1005e830}});
    add<&Block::resize>(table, "Block::resize", {{"hooligans", 0x447e20}, {"logix", 0x1005e850}});
    add<&cleared_block>(table, "Block::clear", {{"hooligans", 0x447e60}, {"logix", 0x1005e890}});
    add<&debug_enabled, Cdecl>(table, "debug_mode", {{"hooligans", 0x4486c0}, {"logix", 0x1005efb0}});
    // tObject, tNode, tList
    add<&destroy_object, Cdecl>(table, "destroy_object", {{"hooligans", 0x447560}, {"logix", 0x1005e1e0}, {"xiiigame", 0x1001cf00}});
    add<&construct_object>(table, "Object::Object", {{"hooligans", 0x447580}, {"logix", 0x1005e200}, {"xiiigame", 0x1001cf20}});
    add<&destruct_object>(table, "Object::~Object", {{"hooligans", 0x447620}, {"logix", 0x1005e270}, {"xiiigame", 0x1001cf50}});
    add<&Object::Own::class_name>(table, "Object::class_name", {{"hooligans", 0x4475b0}, {"logix", 0x1005e230}, {"xiiigame", 0x1001cf60}});
    add<&Object::Own::compare>(table, "Object::compare", {{"hooligans", 0x4475d0}, {"logix", 0x1004b950}, {"xiiigame", 0x1001cfa0}});
    add<&construct_node>(table, "Node::Node", {{"hooligans", 0x4475e0}, {"xiiigame", 0x1001cfb0}});
    add<&Node::Own::assign>(table, "Node::assign", {{"hooligans", 0x447630}, {"logix", 0x1005e280}, {"xiiigame", 0x1001cfd0}});
    add<&Node::Own::free>(table, "Node::free", {{"hooligans", 0x447670}, {"logix", 0x1005e2c0}, {"xiiigame", 0x1001d010}});
    add<&construct_list>(table, "List::List", {{"hooligans", 0x447680}, {"logix", 0x1005e2d0}, {"xiiigame", 0x1001d020}});
    add<&List::Own::assign>(table, "List::assign", {{"hooligans", 0x4476a0}, {"logix", 0x1005e2f0}, {"xiiigame", 0x1001d060}});
    add<&List::Own::free>(table, "List::free", {{"hooligans", 0x447780}, {"logix", 0x1005e3d0}, {"xiiigame", 0x1001d140}});
    add<&List::Own::clear>(table, "List::clear", {{"hooligans", 0x4477a0}, {"logix", 0x1005e3f0}, {"xiiigame", 0x1001d160}});
    add<&List::Own::create_node>(table, "List::create_node", {{"hooligans", 0x447800}, {"logix", 0x1005e450}, {"xiiigame", 0x1001d190}});
    add<&List::at>(table, "List::at", {{"hooligans", 0x4477d0}, {"logix", 0x1005e420}});
    add<&List::append>(table, "List::append", {{"hooligans", 0x447830}, {"logix", 0x1005e480}, {"xiiigame", 0x1001d1d0}});
    add<&List::insert_before>(table, "List::insert_before", {{"hooligans", 0x447890}, {"xiiigame", 0x1001d230}});
    add<&List::insert_after>(table, "List::insert_after", {{"hooligans", 0x447950}, {"xiiigame", 0x1001d2f0}});
    add<&List::move_before>(table, "List::move_before", {{"xiiigame", 0x1001d3b0}});
    add<&List::move_after>(table, "List::move_after", {{"hooligans", 0x447a10}, {"xiiigame", 0x1001d3e0}});
    add<&List::remove>(table, "List::remove", {{"hooligans", 0x447a40}, {"logix", 0x1005e4e0}, {"xiiigame", 0x1001d410}});
    add<&construct_data_node>(table, "DataNode::DataNode", {{"hooligans", 0x447ab0}, {"logix", 0x1005e550}, {"xiiigame", 0x1001d480}});
    add<&DataNode::Own::set_data>(table, "DataNode::set_data", {{"hooligans", 0x447ad0}, {"logix", 0x1005e570}});
    add<&construct_data_list>(table, "DataList::DataList", {{"hooligans", 0x447ae0}, {"xiiigame", 0x1001d5c0}});
    add<&create_data_node>(table, "DataList::create_node", {{"hooligans", 0x447b00}, {"xiiigame", 0x1001d5e0}});
    add<&TextNode::Own::assign>(table, "TextNode::assign", {{"xiiigame", 0x1001d4a0}});
    add<&TextNode::Own::free>(table, "TextNode::free", {{"xiiigame", 0x1001d520}});
    add<&TextNode::Own::set_text>(table, "TextNode::set_text", {{"xiiigame", 0x1001d540}});
    add<&TextNode::Own::compare_key>(table, "TextNode::compare_key", {{"xiiigame", 0x1001d560}});
    add<&TextNode::Own::compare>(table, "TextNode::compare", {{"xiiigame", 0x1001d580}});
    add<&ReferenceList::Own::create_node>(table, "ReferenceList::create_node", {{"hooligans", 0x44a9a0}});
    // XIIIObject
    add<&construct_xiii_object>(table, "XIIIObject::XIIIObject", {{"hooligans", 0x44aa10}, {"logix", 0x1005f290}});
    add<&XIIIObject::Own::assign>(table, "XIIIObject::assign", {{"hooligans", 0x44aa60}, {"logix", 0x1005f2e0}});
    add<&XIIIObject::Own::do_free>(table, "XIIIObject::do_free", {{"hooligans", 0x44ab80}, {"logix", 0x1005f400}});
    add<&XIIIObject::Own::free>(table, "XIIIObject::free", {{"hooligans", 0x44ab90}, {"logix", 0x1005f410}});
    add<&XIIIObject::is_referenced>(table, "XIIIObject::is_referenced", {{"hooligans", 0x44acd0}});
    add<&XIIIObject::refer_to>(table, "XIIIObject::refer_to", {{"hooligans", 0x44acf0}});
    add<&XIIIObject::end_reference_to>(table, "XIIIObject::end_reference_to", {{"hooligans", 0x44ae30}});
    add<&XIIIObject::Own::dereference>(table, "XIIIObject::dereference", {{"hooligans", 0x44af10}, {"logix", 0x1005f550}});
    add<&class_and_bases, Cdecl>(table, "class_and_bases", {{"hooligans", 0x44b200}, {"logix", 0x1005f840}});
    add<&XIIIObject::Own::on_register_object>(table, "XIIIObject::on_register_object", {{"hooligans", 0x44b370}, {"logix", 0x1005f9c0}});
    add<&XIIIObject::register_object>(table, "XIIIObject::register_object", {{"hooligans", 0x44b380}, {"logix", 0x1005f9d0}});
    add<&XIIIObject::Own::do_load_from>(table, "XIIIObject::do_load_from", {{"hooligans", 0x44b520}, {"logix", 0x1005fb70}});
    add<&XIIIObject::load_from>(table, "XIIIObject::load_from", {{"hooligans", 0x44b5c0}, {"logix", 0x1005fc10}});
    add<&XIIIObject::prepare>(table, "XIIIObject::prepare", {{"hooligans", 0x44b6b0}, {"logix", 0x1005fd00}});
    add<&load_object, Cdecl>(table, "load_object", {{"hooligans", 0x44b7a0}, {"logix", 0x1005fdf0}});
    add<&load_object_file, Cdecl>(table, "load_object_file", {{"hooligans", 0x44b980}});
    add<&XIIIObject::Own::do_save_to>(table, "XIIIObject::do_save_to", {{"hooligans", 0x44baf0}, {"logix", 0x1005ffd0}});
    add<&XIIIObject::save_to>(table, "XIIIObject::save_to", {{"hooligans", 0x44bb90}, {"logix", 0x10060070}});
    add<&save_object>(table, "save_object", {{"hooligans", 0x44bc80}, {"logix", 0x10060160}});
    add<&XIIIObject::Own::do_load_property>(table, "XIIIObject::do_load_property", {{"hooligans", 0x44be00}, {"logix", 0x100602e0}});
    add<&load_property>(table, "load_property", {{"hooligans", 0x44c000}, {"logix", 0x100604e0}});
    add<&XIIIObject::Own::do_save_property>(table, "XIIIObject::do_save_property", {{"hooligans", 0x44c110}, {"logix", 0x100605f0}});
    add<&save_property>(table, "save_property", {{"hooligans", 0x44c300}, {"logix", 0x100607e0}});
    add<&construct_class>(table, "Class::Class", {{"hooligans", 0x44a8c0}, {"logix", 0x1005f210}});
    add<&construct_property>(table, "Property::Property", {{"hooligans", 0x44a8f0}, {"logix", 0x1005f240}});
    // XIIINode
    add<&construct_xiii_node>(table, "XIIINode::XIIINode", {{"hooligans", 0x44fe10}, {"logix", 0x10060910}});
    add<&create_xiii_node, Cdecl>(table, "XIIINode::create", {{"hooligans", 0x44ff30}, {"logix", 0x10060a30}});
    add<&XIIINode::Own::do_assign>(table, "XIIINode::do_assign", {{"hooligans", 0x44fe70}, {"logix", 0x10060970}});
    add<&XIIINode::Own::do_free>(table, "XIIINode::do_free", {{"hooligans", 0x44ff00}, {"logix", 0x10060a00}});
    add<&XIIINode::Own::debug_dump>(table, "XIIINode::debug_dump", {{"hooligans", 0x450240}, {"logix", 0x10060dc0}});
    add<&XIIINode::Own::set_name>(table, "XIIINode::set_name", {{"hooligans", 0x450410}, {"logix", 0x10060f90}});
    add<&XIIINode::Own::compare_key>(table, "XIIINode::compare_key", {{"hooligans", 0x450430}, {"logix", 0x10060fb0}});
    add<&XIIINode::Own::compare>(table, "XIIINode::compare", {{"hooligans", 0x450450}, {"logix", 0x10060fd0}});
    add<&XIIINode::Own::set_data>(table, "XIIINode::set_data", {{"hooligans", 0x450490}, {"logix", 0x10061010}});
    add<&XIIINode::Own::unload>(table, "XIIINode::unload", {{"hooligans", 0x4504a0}, {"logix", 0x10061020}});
    add<&XIIINode::Own::do_unload>(table, "XIIINode::do_unload", {{"hooligans", 0x4504c0}, {"logix", 0x10061040}});
    add<&XIIINode::Own::load>(table, "XIIINode::load", {{"hooligans", 0x4504d0}, {"logix", 0x10061050}});
    add<&XIIINode::Own::move_before>(table, "XIIINode::move_before", {{"hooligans", 0x4504f0}, {"logix", 0x10061060}});
    add<&XIIINode::Own::move_after>(table, "XIIINode::move_after", {{"hooligans", 0x450520}, {"logix", 0x10061090}});
    add<&XIIINode::Own::move_to_first>(table, "XIIINode::move_to_first", {{"hooligans", 0x450550}, {"logix", 0x100610c0}});
    add<&XIIINode::Own::move_to_last>(table, "XIIINode::move_to_last", {{"hooligans", 0x450570}, {"logix", 0x100610e0}});
    add<&XIIINode::Own::move_to_first_list>(table, "XIIINode::move_to_first_list", {{"hooligans", 0x450590}, {"logix", 0x10061100}});
    add<&XIIINode::Own::move_to_last_list>(table, "XIIINode::move_to_last_list", {{"hooligans", 0x4505c0}, {"logix", 0x10061130}});
    add<&XIIINode::Own::set_tag>(table, "XIIINode::set_tag", {{"hooligans", 0x4505f0}, {"logix", 0x10061160}});
    add<&XIIINode::Own::set_id>(table, "XIIINode::set_id", {{"hooligans", 0x450600}, {"logix", 0x10061170}, {"xiiigame", 0x1001dad0}});
    add<&XIIINode::handle_message>(table, "XIIINode::handle_message", {{"hooligans", 0x450610}, {"logix", 0x10061190}});
    add<&XIIINode::Own::send_message>(table, "XIIINode::send_message", {{"hooligans", 0x450710}, {"logix", 0x10061290}});
    // XIIIList
    add<&construct_xiii_list>(table, "XIIIList::XIIIList", {{"hooligans", 0x44ec10}, {"logix", 0x10062c70}});
    add<&create_xiii_list, Cdecl>(table, "XIIIList::create", {{"hooligans", 0x44ee20}, {"logix", 0x10062e80}});
    add<&XIIIList::Own::do_assign>(table, "XIIIList::do_assign", {{"hooligans", 0x44ec70}, {"logix", 0x10062cd0}});
    add<&XIIIList::clear>(table, "XIIIList::clear", {{"hooligans", 0x44ed00}, {"logix", 0x10062d60}});
    add<&XIIIList::clear>(table, "XIIIList::do_deactivate", {{"hooligans", 0x44ecf0}, {"logix", 0x10062d50}});
    add<&XIIIList::Own::do_register_object>(table, "XIIIList::do_register_object", {{"hooligans", 0x44ef20}, {"logix", 0x10062fe0}});
    add<&XIIIList::Own::do_unregister_object>(table, "XIIIList::do_unregister_object", {{"hooligans", 0x44ef60}, {"logix", 0x10063020}});
    add<&XIIIList::Own::load_nodes>(table, "XIIIList::load_nodes", {{"hooligans", 0x44ef90}, {"logix", 0x10063050}});
    add<&XIIIList::Own::save_nodes>(table, "XIIIList::save_nodes", {{"hooligans", 0x44eff0}, {"logix", 0x100630b0}});
    add<&XIIIList::Own::dereference>(table, "XIIIList::dereference", {{"hooligans", 0x44f040}, {"logix", 0x10063100}});
    add<&XIIIList::Own::dump_fields>(table, "XIIIList::dump_fields", {{"hooligans", 0x44f110}, {"logix", 0x100631d0}});
    add<&XIIIList::Own::debug_dump>(table, "XIIIList::debug_dump", {{"hooligans", 0x44f190}, {"logix", 0x10063250}});
    add<&XIIIList::contains>(table, "XIIIList::contains", {{"hooligans", 0x44f230}});
    add<&XIIIList::index_of>(table, "XIIIList::index_of", {{"hooligans", 0x44f260}, {"logix", 0x100632f0}});
    add<&XIIIList::at>(table, "XIIIList::at", {{"hooligans", 0x44f290}, {"logix", 0x10063320}});
    add<&XIIIList::Own::find_name>(table, "XIIIList::find_name", {{"hooligans", 0x44f2e0}, {"logix", 0x10063370}});
    add<&XIIIList::Own::find_data>(table, "XIIIList::find_data", {{"hooligans", 0x44f320}, {"logix", 0x100633b0}});
    add<&XIIIList::Own::find_id>(table, "XIIIList::find_id", {{"hooligans", 0x44f340}, {"logix", 0x100633d0}});
    add<&XIIIList::Own::set_unique>(table, "XIIIList::set_unique", {{"hooligans", 0x44f360}, {"logix", 0x100633f0}});
    add<&XIIIList::append>(table, "XIIIList::append", {{"hooligans", 0x44f390}, {"logix", 0x10063430}});
    add<&XIIIList::insert_before>(table, "XIIIList::insert_before", {{"hooligans", 0x44f4b0}, {"logix", 0x10063550}});
    add<&XIIIList::insert_after>(table, "XIIIList::insert_after", {{"hooligans", 0x44f640}, {"logix", 0x100636e0}});
    add<&XIIIList::move_before>(table, "XIIIList::move_before", {{"hooligans", 0x44f7d0}, {"logix", 0x10063870}});
    add<&XIIIList::move_after>(table, "XIIIList::move_after", {{"hooligans", 0x44f820}, {"logix", 0x100638c0}});
    add<&XIIIList::remove>(table, "XIIIList::remove", {{"hooligans", 0x44f870}, {"logix", 0x10063910}});
    add<&XIIIList::remove_at>(table, "XIIIList::remove_at", {{"hooligans", 0x44f9a0}});
    add<&XIIIList::Own::create_node>(table, "XIIIList::create_node", {{"hooligans", 0x44fa00}, {"logix", 0x10063a40}});
    add<&XIIIList::Own::create_named>(table, "XIIIList::create_named", {{"hooligans", 0x44fa60}, {"logix", 0x10063aa0}});
    add<&XIIIList::Own::add_named>(table, "XIIIList::add_named", {{"hooligans", 0x44faa0}, {"logix", 0x10063ae0}});
    add<&XIIIList::add_loaded>(table, "XIIIList::add_loaded", {{"hooligans", 0x44fae0}});
    add<&XIIIList::load_all>(table, "XIIIList::load_all", {{"hooligans", 0x44fb30}});
    add<&XIIIList::unload_all>(table, "XIIIList::unload_all", {{"hooligans", 0x44fb60}});
    add<&XIIIList::raise_tags>(table, "XIIIList::raise_tags", {{"hooligans", 0x44fb90}});
    add<&XIIIList::lower_tags>(table, "XIIIList::lower_tags", {{"hooligans", 0x44fbb0}});
    add<&XIIIList::destroy_tagged>(table, "XIIIList::destroy_tagged", {{"hooligans", 0x44fbd0}});
    add<&XIIIList::populate>(table, "XIIIList::populate", {{"hooligans", 0x44fca0}});
    // XIIIStream
    add<&construct_stream>(table, "XIIIStream::XIIIStream", {{"hooligans", 0x4548a0}});
    add<&XIIIStream::Own::set_name>(table, "XIIIStream::set_name", {{"hooligans", 0x454900}});
    add<&XIIIStream::Own::set_limit>(table, "XIIIStream::set_limit", {{"hooligans", 0x454920}});
    add<&XIIIStream::Own::set_granularity>(table, "XIIIStream::set_granularity", {{"hooligans", 0x454950}});
    add<&XIIIStream::Own::set_error>(table, "XIIIStream::set_error", {{"hooligans", 0x454980}});
    add<&XIIIStream::Own::set_failed>(table, "XIIIStream::set_failed", {{"hooligans", 0x454b40}});
    add<&XIIIStream::Own::check>(table, "XIIIStream::check", {{"hooligans", 0x454b50}});
    add<&XIIIStream::open>(table, "XIIIStream::open", {{"hooligans", 0x454b80}});
    add<&XIIIStream::close>(table, "XIIIStream::close", {{"hooligans", 0x454bc0}});
    add<&XIIIStream::read_some>(table, "XIIIStream::read_some", {{"hooligans", 0x454c00}});
    add<&XIIIStream::read>(table, "XIIIStream::read", {{"hooligans", 0x454c30}, {"logix", 0x100619a0}});
    add<&XIIIStream::read_block>(table, "XIIIStream::read_block", {{"hooligans", 0x454c80}, {"logix", 0x100619f0}});
    add<&XIIIStream::read_chars>(table, "XIIIStream::read_chars", {{"hooligans", 0x454d70}, {"logix", 0x10061ae0}});
    add<&read_plain_text>(table, "XIIIStream::read_text(char)", {{"hooligans", 0x454e10}, {"logix", 0x10061b80}});
    add<&read_counted_text>(table, "XIIIStream::read_text(Text)", {{"hooligans", 0x454f10}, {"logix", 0x10061c80}});
    add<&XIIIStream::read_line>(table, "XIIIStream::read_line", {{"hooligans", 0x455000}});
    add<&XIIIStream::read_bool>(table, "XIIIStream::read_bool", {{"hooligans", 0x455070}, {"logix", 0x10061d70}});
    add<&XIIIStream::read_mark>(table, "XIIIStream::read_mark", {{"hooligans", 0x4550c0}, {"logix", 0x10061dc0}});
    add<&read_byte>(table, "XIIIStream::read_byte", {{"hooligans", 0x455110}, {"logix", 0x10061e10}});
    add<&XIIIStream::read_short>(table, "XIIIStream::read_short", {{"hooligans", 0x455160}, {"logix", 0x10061e60}});
    add<&XIIIStream::read_integer>(table, "XIIIStream::read_integer", {{"hooligans", 0x4551b0}, {"logix", 0x10061eb0}});
    add<&XIIIStream::read_integer64>(table, "XIIIStream::read_integer64", {{"hooligans", 0x455240}, {"logix", 0x10061f40}});
    add<&XIIIStream::read_unsigned_byte>(table, "XIIIStream::read_unsigned_byte", {{"hooligans", 0x455340}, {"logix", 0x10062040}});
    add<&XIIIStream::read_unsigned_short>(table, "XIIIStream::read_unsigned_short", {{"hooligans", 0x4553a0}, {"logix", 0x100620a0}});
    add<&XIIIStream::read_unsigned>(table, "XIIIStream::read_unsigned", {{"hooligans", 0x455410}, {"logix", 0x10062110}});
    add<&read_single>(table, "XIIIStream::read_single", {{"hooligans", 0x4554a0}, {"logix", 0x100621a0}});
    add<&read_double>(table, "XIIIStream::read_double", {{"hooligans", 0x4554f0}, {"logix", 0x100621f0}});
    add<&read_object_from>(table, "XIIIStream::read_object", {{"hooligans", 0x455540}, {"logix", 0x10062240}});
    add<&read_four_bytes>(table, "XIIIStream::read_four_bytes", {{"hooligans", 0x4555d0}, {"logix", 0x100622d0}});
    add<&XIIIStream::write_some>(table, "XIIIStream::write_some", {{"hooligans", 0x455620}});
    add<&XIIIStream::write>(table, "XIIIStream::write", {{"hooligans", 0x455650}, {"logix", 0x10062320}});
    add<&write_block>(table, "XIIIStream::write_block", {{"hooligans", 0x4556a0}, {"logix", 0x10062370}});
    add<&write_plain_text>(table, "XIIIStream::write_text(char)", {{"hooligans", 0x455770}, {"logix", 0x10062440}});
    add<&write_counted_text>(table, "XIIIStream::write_text(Text)", {{"hooligans", 0x455860}, {"logix", 0x10062530}});
    add<&XIIIStream::write_chars>(table, "XIIIStream::write_chars", {{"hooligans", 0x455930}});
    add<&XIIIStream::write_byte_times>(table, "XIIIStream::write_byte_times", {{"hooligans", 0x455b90}});
    add<&XIIIStream::write_byte>(table, "XIIIStream::write_byte", {{"hooligans", 0x455c00}, {"logix", 0x10062600}});
    add<&XIIIStream::write_short>(table, "XIIIStream::write_short", {{"hooligans", 0x455c50}, {"logix", 0x10062650}});
    add<&XIIIStream::write_integer>(table, "XIIIStream::write_integer", {{"hooligans", 0x455cb0}, {"logix", 0x100626b0}});
    add<&XIIIStream::write_integer64>(table, "XIIIStream::write_integer64", {{"hooligans", 0x455d40}, {"logix", 0x10062740}});
    add<&write_byte_at>(table, "XIIIStream::write_byte_at", {{"hooligans", 0x455e30}, {"logix", 0x10062830}});
    add<&write_short_at>(table, "XIIIStream::write_short_at", {{"hooligans", 0x455e80}, {"logix", 0x10062880}});
    add<&write_integer_at>(table, "XIIIStream::write_integer_at", {{"hooligans", 0x455ee0}, {"logix", 0x100628e0}});
    add<&write_single>(table, "XIIIStream::write_single", {{"hooligans", 0x455f70}, {"logix", 0x10062970}});
    add<&write_double>(table, "XIIIStream::write_double", {{"hooligans", 0x455fc0}, {"logix", 0x100629c0}});
    add<&write_object_to>(table, "XIIIStream::write_object", {{"hooligans", 0x456010}, {"logix", 0x10062a10}});
    add<&write_four_bytes>(table, "XIIIStream::write_four_bytes", {{"hooligans", 0x4560a0}, {"logix", 0x10062aa0}});
    add<&XIIIStream::Own::set_version>(table, "XIIIStream::set_version", {{"hooligans", 0x4560f0}});
    add<&XIIIStream::Own::read_header>(table, "XIIIStream::read_header", {{"hooligans", 0x456110}});
    add<&XIIIStream::Own::write_header>(table, "XIIIStream::write_header", {{"hooligans", 0x456250}});
    add<&XIIIStream::Own::do_seek>(table, "XIIIStream::do_seek", {{"hooligans", 0x456340}});
    add<&XIIIStream::tell>(table, "XIIIStream::tell", {{"hooligans", 0x456350}, {"logix", 0x10062af0}});
    add<&XIIIStream::seek>(table, "XIIIStream::seek", {{"hooligans", 0x456380}, {"logix", 0x10062b20}});
    add<&XIIIStream::Own::do_flush>(table, "XIIIStream::do_flush", {{"hooligans", 0x4563c0}});
    // XIIIMemoryStream and XIIIFileStream
    add<&construct_memory_stream>(table, "XIIIMemoryStream::XIIIMemoryStream", {{"hooligans", 0x4563f0}});
    add<&destruct_memory_stream>(table, "XIIIMemoryStream::~XIIIMemoryStream", {{"hooligans", 0x456440}});
    add<&XIIIMemoryStream::Own::do_open>(table, "XIIIMemoryStream::do_open", {{"hooligans", 0x456480}});
    add<&XIIIMemoryStream::open>(table, "XIIIMemoryStream::open", {{"hooligans", 0x4564c0}});
    add<&XIIIMemoryStream::Own::do_close>(table, "XIIIMemoryStream::do_close", {{"hooligans", 0x456500}});
    add<&XIIIMemoryStream::Own::do_read>(table, "XIIIMemoryStream::do_read", {{"hooligans", 0x456530}});
    add<&XIIIMemoryStream::Own::do_write>(table, "XIIIMemoryStream::do_write", {{"hooligans", 0x4565a0}});
    add<&XIIIMemoryStream::Own::do_seek>(table, "XIIIMemoryStream::do_seek", {{"hooligans", 0x456650}});
    add<&XIIIMemoryStream::Own::set_size>(table, "XIIIMemoryStream::set_size", {{"hooligans", 0x4566e0}});
    add<&XIIIMemoryStream::Own::set_growth>(table, "XIIIMemoryStream::set_growth", {{"hooligans", 0x456740}});
    add<&XIIIMemoryStream::Own::grow>(table, "XIIIMemoryStream::grow", {{"hooligans", 0x456770}});
    add<&construct_file_stream>(table, "XIIIFileStream::XIIIFileStream", {{"hooligans", 0x4567d0}});
    add<&XIIIFileStream::Own::do_free>(table, "XIIIFileStream::do_free", {{"hooligans", 0x456830}});
    add<&XIIIFileStream::Own::catch_error>(table, "XIIIFileStream::catch_error", {{"hooligans", 0x456870}});
    add<&XIIIFileStream::Own::dump_error>(table, "XIIIFileStream::dump_error", {{"hooligans", 0x456880}});
    add<&fetch_handle>(table, "XIIIFileStream::fetch_handle", {{"hooligans", 0x4568a0}});
    add<&XIIIFileStream::Own::set_handle>(table, "XIIIFileStream::set_handle", {{"hooligans", 0x4568b0}});
    add<&XIIIFileStream::Own::get_handle>(table, "XIIIFileStream::get_handle", {{"hooligans", 0x4568d0}});
    add<&XIIIFileStream::Own::open_compound>(table, "XIIIFileStream::open_compound", {{"hooligans", 0x4568f0}});
    add<&XIIIFileStream::Own::set_file_mode>(table, "XIIIFileStream::set_file_mode", {{"hooligans", 0x456940}});
    add<&XIIIFileStream::Own::set_open_mode>(table, "XIIIFileStream::set_open_mode", {{"hooligans", 0x456960}});
    add<&XIIIFileStream::Own::set_share_mode>(table, "XIIIFileStream::set_share_mode", {{"hooligans", 0x456980}});
    add<&XIIIFileStream::Own::do_open>(table, "XIIIFileStream::do_open", {{"hooligans", 0x4569a0}});
    add<&XIIIFileStream::open>(table, "XIIIFileStream::open", {{"hooligans", 0x4569e0}});
    add<&XIIIFileStream::open_for_reading>(table, "XIIIFileStream::open_for_reading", {{"hooligans", 0x456a40}});
    add<&XIIIFileStream::Own::do_close>(table, "XIIIFileStream::do_close", {{"hooligans", 0x456a90}});
    add<&XIIIFileStream::Own::do_write>(table, "XIIIFileStream::do_write", {{"hooligans", 0x456ae0}});
    add<&XIIIFileStream::Own::do_read>(table, "XIIIFileStream::do_read", {{"hooligans", 0x456b10}});
    add<&XIIIFileStream::Own::do_seek>(table, "XIIIFileStream::do_seek", {{"hooligans", 0x456b40}});
    add<&XIIIFileStream::Own::do_flush>(table, "XIIIFileStream::do_flush", {{"hooligans", 0x456b60}});
    // XIIIObjects
    add<&construct_objects>(table, "XIIIObjects::XIIIObjects", {{"hooligans", 0x466c30}, {"logix", 0x100612d0}});
    add<&destruct_objects>(table, "XIIIObjects::~XIIIObjects", {{"hooligans", 0x466d10}, {"logix", 0x100613b0}});
    add<&create_objects, Cdecl>(table, "XIIIObjects::create", {{"hooligans", 0x466e40}, {"logix", 0x100614e0}});
    add<&compare_places, Cdecl>(table, "compare_places", {{"hooligans", 0x4672a0}, {"logix", 0x10061960}});
    add<&XIIIObjects::Own::assign>(table, "XIIIObjects::assign", {{"hooligans", 0x466d80}, {"logix", 0x10061420}});
    add<&XIIIObjects::Own::do_deactivate>(table, "XIIIObjects::do_deactivate", {{"hooligans", 0x466e20}, {"logix", 0x100614c0}});
    add<&XIIIObjects::Own::do_register_object>(table, "XIIIObjects::do_register_object", {{"hooligans", 0x467080}, {"logix", 0x10061740}});
    add<&XIIIObjects::Own::do_unregister_object>(table, "XIIIObjects::do_unregister_object", {{"hooligans", 0x4670c0}, {"logix", 0x10061780}});
    add<&XIIIObjects::Own::load_growth>(table, "XIIIObjects::load_growth", {{"hooligans", 0x467020}, {"logix", 0x100616e0}});
    add<&XIIIObjects::Own::save_growth>(table, "XIIIObjects::save_growth", {{"hooligans", 0x467070}, {"logix", 0x10061730}});
    add<&XIIIObjects::Own::load_objects>(table, "XIIIObjects::load_objects", {{"hooligans", 0x467110}, {"logix", 0x100617d0}});
    add<&XIIIObjects::Own::save_objects>(table, "XIIIObjects::save_objects", {{"hooligans", 0x4671f0}, {"logix", 0x100618b0}});
    // random numbers
    add<&seed_random_by_clock, Cdecl>(table, "seed_random_by_clock", {{"hooligans", 0x459520}});
    add<&seed_random, Cdecl>(table, "seed_random", {{"hooligans", 0x459540}, {"logix", 0x10062b80}});
    add<&random_state, Cdecl>(table, "random_state", {{"hooligans", 0x459560}});
    add<&random_up_to, Cdecl>(table, "random_up_to", {{"hooligans", 0x459570}, {"logix", 0x10062ba0}});
    add<&random_between, Cdecl>(table, "random_between", {{"hooligans", 0x4595e0}});
    add<&random_around_middle, Cdecl>(table, "random_around_middle", {{"hooligans", 0x459660}});
    add<&random_fraction, Cdecl>(table, "random_fraction", {{"hooligans", 0x459740}, {"logix", 0x10062c10}});
    // ---- end ----
    add_schema(table);
    return table;
}
} // namespace
std::span<const port::Binding> bindings() {
    static const Table table = make_table();
    return table;
}
} // namespace hgn::base
