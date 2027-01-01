// Where the functions of this module sit in the original files. The compiler put a copy of the library into each of them.
#include "base/bindings.h"
#include "base/array.h"
#include "base/debug.h"
#include "base/cell.h"
#include "base/engine.h"
#include "base/image.h"
#include "base/list.h"
#include "base/objects.h"
#include "base/page.h"
#include "base/resources.h"
#include "base/platform.h"
#include "base/random.h"
#include "base/schema.h"
#include "base/stream.h"
#include "base/text.h"
#include "core/log.h"
#include "port/compiler.h"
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
// The jump of the bridge takes five bytes. Some functions are shorter: then only padding may lie behind them.
bool has_room(const char* module, addr at) {
    const guest::Module* const m = guest::find_module(module);
    if (!m) return true;                          // it is not loaded any more
    const auto* const code = guest::ptr<const uint8_t>(m->base + (at - m->preferred));
    int size = 0;
    if ((code[0] == 0x32 || code[0] == 0x33) && code[1] == 0xc0) size = 2; // xor al, al; xor eax, eax
    else if (code[0] == 0xb0) size = 2;           // mov al, value
    if (code[size] == 0xc3) size += 1;            // ret
    else if (code[size] == 0xc2) size += 3;
    else return true;
    for (; size < 5; ++size) if (code[size] != 0x90 && code[size] != 0xcc) return false;
    return true;
}
template <auto Fn, port::Convention C = Thiscall> void add(Table& table, const char* name, std::initializer_list<Places> places) {
    for (const Places& p : places)
        for (const addr at : p.at) {
            const std::string_view module = p.module;
            if (!has_room(p.module, at)) log::error(log::Cat::Compat, "{}: no room for a jump at {:#x}", name, at);
            else if (module == "hooligans") table.push_back(port::bind<&Plain<Fn, kProgram>::run, C>(p.module, at, name));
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

XIIIObjects* create_objects(const Library& library) {
    const auto object = guest::ptr<XIIIObjects>(allocate(sizeof(XIIIObjects)));
    return object ? construct_objects(library, object, true) : nullptr;
}
int compare_places(const addr* a, const addr* b) { return int32_t(*a - *b) >> 3; } // set for a moment by the constructor of XIIIObjects

void seed_random_by_clock() { Random(kProgram).seed(platform::get_system_up_time()); }
uint32_t seed_random(const Library& library, uint32_t value) { return Random(library).seed(value); }
uint32_t random_state(const Library& library) { return Random(library).state(); }
int32_t random_up_to(const Library& library, int32_t last) { return Random(library).up_to(last); }
int32_t random_between(const Library& library, int32_t first, int32_t last) { return Random(library).between(first, last); }
int32_t random_around_middle(const Library& library, int32_t first, int32_t last) { return Random(library).around_middle(first, last); }
double random_fraction(const Library& library) { return Random(library).fraction(); }

void preload_level(XIIILevel* level, const char* background, int32_t left, int32_t top, const char* picture, int32_t gauge_left, int32_t gauge_top, const char* gauge, const char* gauge_back, const char* sound,
    int32_t button_left, int32_t button_top, const char* a, const char* b, const char* c, const char* d, const char* e) {
    XIIILevel::Own::preload(level, {background, left, top, picture, gauge_left, gauge_top, gauge, gauge_back, sound, button_left, button_top, {a, b, c, d, e}});
}
// Virtual functions in which a class does nothing, with N arguments.
template <class Arguments> struct NothingWith;
template <size_t... I> struct NothingWith<std::index_sequence<I...>> { static void call(void*, decltype(uint32_t(I))...) {} };
template <size_t N> struct Nothing : NothingWith<std::make_index_sequence<N>> {};
template <bool Value, class Arguments> struct AnswerWith;
template <bool Value, size_t... I> struct AnswerWith<Value, std::index_sequence<I...>> { static bool call(void*, decltype(uint32_t(I))...) { return Value; } };
template <bool Value, size_t N> struct Answer : AnswerWith<Value, std::make_index_sequence<N>> {};
uint32_t answer_zero(void*) { return 0; }
Object* delete_object(const Library& library, Object* object, uint32_t flags) { // the destructor and, with flag 1, the memory
    destruct_object(library, object);
    if (flags & 1) guest::free(guest::to_guest(object));
    return object;
}
int trailing_zeros(uint32_t v) { return v ? std::countr_zero(v) : 0; }
// Functions with a format and any number of arguments behind it.
template <int First> std::string formatted(const guest::Call& c) { return format_text(guest::ptr<const char>(c.args[First]), c.args + First + 1); }
void print_debug(guest::Call& c) { if (debug_mode()) write_debug_text(formatted<0>(c)); }
void print_warning(guest::Call& c) { write_warning_text(formatted<0>(c)); }
void print_error(guest::Call& c) { write_error_text(formatted<0>(c)); }
void print_to_stream(guest::Call& c) { c.r.eax = guest::ref<XIIIStream>(c.args[0]).write_chars(formatted<1>(c).c_str(), false); }
template <uint32_t Slot> void print_on_page(guest::Call& c) { // the original has no check of the length
    port::Temporary<std::array<char, 4096>> text;
    formatted<1>(c).copy(text->data(), text->size() - 1);
    port::virtual_call<int32_t>(guest::ptr<XIIIPage>(c.args[0]), Slot, static_cast<const char*>(text->data()));
}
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
    // The game keeps the CRT's C locale, independent of the player's desktop locale.
    port::bind_library<&make_upper>("hooligans", 0x4b4880, "_strupr"),
    port::bind_library<&port::destroy_array, Stdcall>("hooligans", 0x4b4a00, "destroy_array"),
    port::bind_library<&port::destroy_remaining, Stdcall>("hooligans", 0x4b4ab0, "destroy_remaining"),
    port::bind_library<&port::destroy_exception<0x5037bc>, Thiscall>("hooligans", 0x404660, "exception::~exception"),
    port::bind_library<&next_part, Cdecl>("hooligans", 0x49e250, "strtok"),
    port::bind_library<&heap_alloc>("hooligans", 0x49da00, "heap_alloc"),
    port::bind_library<&heap_alloc>("logix", 0x1006a510, "heap_alloc"),
    port::bind_library<&heap_alloc>("xiiigame", 0x10020310, "heap_alloc"),
    port::bind_library<&heap_calloc>("hooligans", 0x4acb80, "heap_calloc"),
    port::bind_library<&heap_calloc>("logix", 0x100773f0, "heap_calloc"),
    port::bind_library<&heap_calloc>("xiiigame", 0x1002d5e0, "heap_calloc"),
    port::bind_library<&heap_realloc>("hooligans", 0x49f1d0, "heap_realloc"),
    port::bind_library<&heap_realloc>("logix", 0x1006ae90, "heap_realloc"),
    port::bind_library<&heap_realloc>("xiiigame", 0x10020f40, "heap_realloc"),
    port::bind_library<&heap_free>("hooligans", 0x49d8d0, "heap_free"),
    port::bind_library<&heap_free>("logix", 0x1006ae20, "heap_free"),
    port::bind_library<&heap_free>("xiiigame", 0x10020380, "heap_free"),
    port::bind_library<&heap_size>("hooligans", 0x4abf70, "heap_size"),
    port::bind_library<&heap_size>("logix", 0x1006e590, "heap_size"),
    port::bind_library<&readable_name, Thiscall>("hooligans", 0x49eb20, "type_info::name"),
    port::bind_library<&readable_name, Thiscall>("logix", 0x1006a9b0, "type_info::name"),
    port::bind_library<&readable_name, Thiscall>("xiiigame", 0x10021d40, "type_info::name"),
};

Table make_table() {
    Table table(std::begin(kLibrary), std::end(kLibrary));
    table.push_back(open_ended("hooligans", 0x45d280, "XIIIPage::print(format)", &print_on_page<XIIIPage::kPrint>, port::Result::None));
    table.push_back(open_ended("hooligans", 0x45d5a0, "XIIIPage::print_centered(format)", &print_on_page<XIIIPage::kPrintCentered>, port::Result::None));
    table.push_back(open_ended("hooligans", 0x4486d0, "print_debug", &print_debug, port::Result::None));
    table.push_back(open_ended("logix", 0x1005efc0, "print_debug", &print_debug, port::Result::None));
    table.push_back(open_ended("xiiigame", 0x1001cbd0, "print_debug", &print_debug, port::Result::None));
    table.push_back(open_ended("xiiigame", 0x1001cc60, "print_warning", &print_warning, port::Result::None));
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
    // Non-deleting base destructor jumps. Like their targets in the schema, these only leave the tObject table.
    add<&destruct_object>(table, "XIIIList::~XIIIList", {{"hooligans", 0x401ab0}});
    add<&destruct_object>(table, "XIIILevel::~XIIILevel", {{"hooligans", 0x404cc0}});
    add<&destruct_object>(table, "XIIISprite::~XIIISprite", {{"hooligans", 0x407b00}});
    add<&destruct_object>(table, "XIIIEngine::~XIIIEngine", {{"hooligans", 0x409a10}});
    add<&destruct_object>(table, "XIIICell::~XIIICell", {{"hooligans", 0x40c700}});
    add<&destruct_object>(table, "XIIIButton::~XIIIButton", {{"hooligans", 0x413d00}});
    add<&destruct_object>(table, "XIIIScrollBar::~XIIIScrollBar", {{"hooligans", 0x413d30}});
    add<&destruct_object>(table, "XIIIDesktop::~XIIIDesktop", {{"hooligans", 0x436c40}});
    add<&destruct_object>(table, "XIIISelector::~XIIISelector", {{"hooligans", 0x437460}});
    add<&destruct_object>(table, "XIIISoundList::~XIIISoundList", {{"hooligans", 0x437e70}});
    add<&destruct_object>(table, "XIIISortedList::~XIIISortedList", {{"hooligans", 0x43bbd0}});
    add<&destruct_object>(table, "XIIISequenceList::~XIIISequenceList", {{"hooligans", 0x43bc00}});
    add<&destruct_object>(table, "XIIISoundNode::~XIIISoundNode", {{"hooligans", 0x4441d0}});
    add<&destruct_object>(table, "XIIIObject::~XIIIObject", {{"hooligans", 0x447220}});
    add<&destruct_object>(table, "HGEffect::~HGEffect", {{"hooligans", 0x474670}});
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
    add<&XIIIList::report_population_failure>(table, "XIIIList::report_population_failure", {{"hooligans", 0x44fc00}});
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
    add<&XIIIFileStream::fetch_handle>(table, "XIIIFileStream::fetch_handle", {{"hooligans", 0x4568a0}});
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
    add<&destruct_objects>(table, "XIIIObjects::~XIIIObjects (base)", {{"hooligans", 0x47c5c0}});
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
    // tImage
    add<&construct_image>(table, "Image::Image", {{"hooligans", 0x448780}});
    add<&Image::Own::free>(table, "Image::free", {{"hooligans", 0x4487f0}, {"xiiigame", 0x1001d650}});
    add<&Image::Own::assign>(table, "Image::assign", {{"hooligans", 0x448800}, {"xiiigame", 0x1001d660}});
    add<&Image::Own::set_version>(table, "Image::set_version", {{"hooligans", 0x448930}, {"xiiigame", 0x1001d790}});
    add<&Image::Own::pitch_for>(table, "Image::pitch_for", {{"hooligans", 0x448990}, {"xiiigame", 0x1001d7f0}});
    add<&Image::Own::set_size>(table, "Image::set_size", {{"hooligans", 0x4489a0}, {"xiiigame", 0x1001d800}});
    add<&Image::Own::set_flags>(table, "Image::set_flags", {{"hooligans", 0x448b80}, {"xiiigame", 0x1001d9e0}});
    add<&Image::Own::set_origin>(table, "Image::set_origin", {{"hooligans", 0x448b90}, {"xiiigame", 0x1001d9f0}});
    add<&Image::Own::set_kind>(table, "Image::set_kind", {{"hooligans", 0x448bb0}, {"xiiigame", 0x1001da10}});
    add<&Image::Own::set_format>(table, "Image::set_format", {{"hooligans", 0x448ac0}, {"xiiigame", 0x1001d920}});
    add<&Image::Own::blt>(table, "Image::blt", {{"hooligans", 0x448ec0}, {"xiiigame", 0x1001dd30}});
    add<&Image::Own::set_name>(table, "Image::set_name", {{"hooligans", 0x448970}, {"xiiigame", 0x1001d7d0}});
    add<&Image::Own::set_color>(table, "Image::set_color", {{"hooligans", 0x448c70}, {"xiiigame", 0x1001dae0}});
    add<&Image::Own::create>(table, "Image::create", {{"hooligans", 0x4494c0}, {"xiiigame", 0x1001e330}});
    add<&Image::Own::clear>(table, "Image::clear", {{"hooligans", 0x449590}, {"xiiigame", 0x1001e400}});
    add<&Image::Own::load_from>(table, "Image::load_from", {{"hooligans", 0x449600}, {"xiiigame", 0x1001e470}});
    add<&Image::Own::save_to>(table, "Image::save_to", {{"hooligans", 0x449b00}, {"xiiigame", 0x1001e970}});
    add<&Image::Own::copy_from>(table, "Image::copy_from", {{"hooligans", 0x449f60}, {"xiiigame", 0x1001edd0}});
    add<&Image::Own::copy_to>(table, "Image::copy_to", {{"hooligans", 0x44a130}, {"xiiigame", 0x1001efa0}});
    add<&Image::Own::convert_image>(table, "Image::convert_image", {{"hooligans", 0x44a500}, {"xiiigame", 0x1001f370}});
    add<&Image::Own::convert_graphic>(table, "Image::convert_graphic", {{"hooligans", 0x44a350}, {"xiiigame", 0x1001f1c0}});
    add<&PixelReader::rgb555, Cdecl>(table, "PixelReader::rgb555", {{"hooligans", 0x448c90}, {"xiiigame", 0x1001db00}});
    add<&PixelReader::bgr555, Cdecl>(table, "PixelReader::bgr555", {{"hooligans", 0x448cc0}, {"xiiigame", 0x1001db30}});
    add<&PixelReader::rgb565, Cdecl>(table, "PixelReader::rgb565", {{"hooligans", 0x448cf0}, {"xiiigame", 0x1001db60}});
    add<&PixelReader::bgr565, Cdecl>(table, "PixelReader::bgr565", {{"hooligans", 0x448d20}, {"xiiigame", 0x1001db90}});
    add<&PixelReader::bgr888, Cdecl>(table, "PixelReader::bgr888", {{"hooligans", 0x448d50}, {"xiiigame", 0x1001dbd0}});
    add<&PixelReader::rgb888, Cdecl>(table, "PixelReader::rgb888", {{"hooligans", 0x448e70}, {"xiiigame", 0x1001dcf0}});
    add<&PixelReader::rgb8888, Cdecl>(table, "PixelReader::rgb8888", {{"hooligans", 0x448e90}, {"xiiigame", 0x1001dbc0}});
    add<&PixelReader::bgr888, Cdecl>(table, "PixelWriter::bgr888", {{"hooligans", 0x448ea0}, {"xiiigame", 0x1001dd10}});
    add<&PixelWriter::rgb555, Cdecl>(table, "PixelWriter::rgb555", {{"hooligans", 0x448d70}, {"xiiigame", 0x1001dbf0}});
    add<&PixelWriter::bgr555, Cdecl>(table, "PixelWriter::bgr555", {{"hooligans", 0x448db0}, {"xiiigame", 0x1001dc30}});
    add<&PixelWriter::rgb565, Cdecl>(table, "PixelWriter::rgb565", {{"hooligans", 0x448df0}, {"xiiigame", 0x1001dc70}});
    add<&PixelWriter::bgr565, Cdecl>(table, "PixelWriter::bgr565", {{"hooligans", 0x448e30}, {"xiiigame", 0x1001dcb0}});
    // XIIISortedList
    add<&construct_sorted_list>(table, "XIIISortedList::XIIISortedList", {{"hooligans", 0x46cab0}});
    add<&create_sorted_list, Cdecl>(table, "XIIISortedList::create", {{"hooligans", 0x46cdd0}});
    add<&XIIISortedList::Own::do_free>(table, "XIIISortedList::do_free", {{"hooligans", 0x46cb50}});
    add<&XIIISortedList::Own::do_clear>(table, "XIIISortedList::do_clear", {{"hooligans", 0x46cb70}});
    add<&XIIISortedList::Own::do_attach>(table, "XIIISortedList::do_attach", {{"hooligans", 0x46cb90}});
    add<&XIIISortedList::Own::do_detach>(table, "XIIISortedList::do_detach", {{"hooligans", 0x46cc70}});
    add<&XIIISortedList::Own::do_prepare>(table, "XIIISortedList::do_prepare", {{"hooligans", 0x46ccd0}});
    add<&XIIISortedList::Own::find_name>(table, "XIIISortedList::find_name", {{"hooligans", 0x46cec0}});
    add<&XIIISortedList::Own::add_named>(table, "XIIISortedList::add_named", {{"hooligans", 0x46cf10}});
    // XIIIGraphicNode
    add<&construct_graphic_node>(table, "XIIIGraphicNode::XIIIGraphicNode", {{"hooligans", 0x44c430}});
    add<&create_graphic_node, Cdecl>(table, "XIIIGraphicNode::create", {{"hooligans", 0x44c630, 0x450950}});
    add<&XIIIGraphicNode::Own::do_assign>(table, "XIIIGraphicNode::do_assign", {{"hooligans", 0x44c4e0}});
    add<&XIIIGraphicNode::Own::do_free>(table, "XIIIGraphicNode::do_free", {{"hooligans", 0x44c5f0}});
    add<&XIIIGraphicNode::Own::do_save_to>(table, "XIIIGraphicNode::do_save_to", {{"hooligans", 0x44d280}});
    add<&XIIIGraphicNode::Own::load_pixels>(table, "XIIIGraphicNode::load_pixels", {{"hooligans", 0x44d3c0}});
    add<&XIIIGraphicNode::Own::save_pixels>(table, "XIIIGraphicNode::save_pixels", {{"hooligans", 0x44d4f0}});
    add<&XIIIGraphicNode::Own::dump_fields>(table, "XIIIGraphicNode::dump_fields", {{"hooligans", 0x44d710}});
    add<&XIIIGraphicNode::Own::set_data>(table, "XIIIGraphicNode::set_data", {{"hooligans", 0x44d730}});
    add<&XIIIGraphicNode::Own::do_unload>(table, "XIIIGraphicNode::do_unload", {{"hooligans", 0x44d8e0}});
    add<&XIIIGraphicNode::Own::load>(table, "XIIIGraphicNode::load", {{"hooligans", 0x44d790}});
    add<&XIIIGraphicNode::Own::copy_data>(table, "XIIIGraphicNode::copy_data", {{"hooligans", 0x44d810}});
    add<&XIIIGraphicNode::Own::take_image>(table, "XIIIGraphicNode::take_image", {{"hooligans", 0x44d690}});
    add<&XIIIGraphicNode::Own::give_image>(table, "XIIIGraphicNode::give_image", {{"hooligans", 0x44d6f0}});
    add<&XIIIGraphicNode::Own::set_store_pixels>(table, "XIIIGraphicNode::set_store_pixels", {{"hooligans", 0x44d670}});
    add<&XIIIGraphicNode::Own::move_to>(table, "XIIIGraphicNode::move_to", {{"hooligans", 0x471bb0}});
    add<&XIIIGraphicNode::Own::set_size>(table, "XIIIGraphicNode::set_size", {{"hooligans", 0x44d950}});
    add<&XIIIGraphicNode::Own::set_stretch>(table, "XIIIGraphicNode::set_stretch", {{"hooligans", 0x44d970}});
    add<&XIIIGraphicNode::Own::clear_source_key>(table, "XIIIGraphicNode::clear_source_key", {{"hooligans", 0x44d9b0}});
    add<&XIIIGraphicNode::Own::set_default_source_key>(table, "XIIIGraphicNode::set_default_source_key", {{"hooligans", 0x44d9c0}});
    add<&XIIIGraphicNode::Own::set_source_key>(table, "XIIIGraphicNode::set_source_key", {{"hooligans", 0x44d9e0}});
    add<&XIIIGraphicNode::Own::set_source_keys>(table, "XIIIGraphicNode::set_source_keys", {{"hooligans", 0x44da10}});
    add<&XIIIGraphicNode::Own::clear_target_key>(table, "XIIIGraphicNode::clear_target_key", {{"hooligans", 0x44da50}});
    add<&XIIIGraphicNode::Own::set_target_key>(table, "XIIIGraphicNode::set_target_key", {{"hooligans", 0x44da60}});
    add<&XIIIGraphicNode::Own::set_target_keys>(table, "XIIIGraphicNode::set_target_keys", {{"hooligans", 0x44da90}});
    add<&XIIIGraphicNode::Own::set_fill_color>(table, "XIIIGraphicNode::set_fill_color", {{"hooligans", 0x44dad0}});
    add<&XIIIGraphicNode::Own::set_alpha>(table, "XIIIGraphicNode::set_alpha", {{"hooligans", 0x44eb50}});
    add<&XIIIGraphicNode::give_back>(table, "XIIIGraphicNode::give_back", {{"hooligans", 0x44c620}});
    add<&XIIIGraphicNode::pixel_at>(table, "XIIIGraphicNode::pixel_at", {{"hooligans", 0x44d980}});
    add<&XIIIGraphicNode::fill_with>(table, "XIIIGraphicNode::fill_with", {{"hooligans", 0x44daf0}});
    add<&XIIIGraphicNode::fill>(table, "XIIIGraphicNode::fill", {{"hooligans", 0x44db20}});
    add<&XIIIGraphicNode::copy>(table, "XIIIGraphicNode::copy", {{"hooligans", 0x44db40}});
    add<&XIIIGraphicNode::copy_part>(table, "XIIIGraphicNode::copy_part", {{"hooligans", 0x44dbf0}});
    add<&XIIIGraphicNode::render_to>(table, "XIIIGraphicNode::render_to", {{"hooligans", 0x44dd10}});
    add<&XIIIGraphicNode::replace_ink_and_paper>(table, "XIIIGraphicNode::replace_ink_and_paper", {{"hooligans", 0x44e270}});
    add<&XIIIGraphicNode::replace_paper>(table, "XIIIGraphicNode::replace_paper", {{"hooligans", 0x44e340}});
    add<&XIIIGraphicNode::create_lock>(table, "XIIIGraphicNode::create_lock", {{"hooligans", 0x44e400}});
    add<&XIIIGraphicNode::release_lock>(table, "XIIIGraphicNode::release_lock", {{"hooligans", 0x44e4d0}});
    add<&XIIIGraphicNode::draw_frame>(table, "XIIIGraphicNode::draw_frame", {{"hooligans", 0x44e4f0}});
    add<&XIIIGraphicNode::draw_box>(table, "XIIIGraphicNode::draw_box", {{"hooligans", 0x44e560}});
    add<&XIIIGraphicNode::draw_ellipse>(table, "XIIIGraphicNode::draw_ellipse", {{"hooligans", 0x44e580}});
    add<&XIIIGraphicNode::flood_row>(table, "XIIIGraphicNode::flood_row", {{"hooligans", 0x44e770}});
    add<&XIIIGraphicNode::flood_column>(table, "XIIIGraphicNode::flood_column", {{"hooligans", 0x44e930}});
    add<&XIIIGraphicNode::flood>(table, "XIIIGraphicNode::flood", {{"hooligans", 0x44eb00}});
    add<&XIIIGraphicNode::end_alpha>(table, "XIIIGraphicNode::end_alpha", {{"hooligans", 0x44eb70}});
    add<&XIIIGraphicNode::set_alpha_factor>(table, "XIIIGraphicNode::set_alpha_factor", {{"hooligans", 0x44eb80}});
    add<&XIIIGraphicNode::load_alpha>(table, "XIIIGraphicNode::load_alpha", {{"hooligans", 0x44eba0}});
    // XIIIGraphicList
    add<&construct_graphic_list>(table, "XIIIGraphicList::XIIIGraphicList", {{"hooligans", 0x450750}});
    add<&create_graphic_list, Cdecl>(table, "XIIIGraphicList::create", {{"hooligans", 0x450840, 0x456e70}});
    add<&XIIIGraphicList::Own::do_free>(table, "XIIIGraphicList::do_free", {{"hooligans", 0x450820}});
    add<&XIIIGraphicList::Own::set_from_files>(table, "XIIIGraphicList::set_from_files", {{"hooligans", 0x450c10}});
    add<&XIIIGraphicList::Own::set_image_format>(table, "XIIIGraphicList::set_image_format", {{"hooligans", 0x450d30}});
    add<&XIIIGraphicList::add_filled>(table, "XIIIGraphicList::add_filled", {{"hooligans", 0x4509b0}});
    add<&XIIIGraphicList::add_empty>(table, "XIIIGraphicList::add_empty", {{"hooligans", 0x450be0}});
    add<&XIIIGraphicList::add_file>(table, "XIIIGraphicList::add_file", {{"hooligans", 0x450c30}});
    add<&XIIIGraphicList::add_file_at>(table, "XIIIGraphicList::add_file_at", {{"hooligans", 0x450cd0}});
    add<&XIIIGraphicList::borrow>(table, "XIIIGraphicList::borrow", {{"hooligans", 0x450d70}});
    add<&XIIIGraphicList::take_back>(table, "XIIIGraphicList::take_back", {{"hooligans", 0x450e30}});
    // XIIIAnimator
    add<&construct_animator>(table, "XIIIAnimator::XIIIAnimator", {{"hooligans", 0x4584d0}});
    add<&create_animator, Cdecl>(table, "XIIIAnimator::create", {{"hooligans", 0x4585b0}});
    add<&XIIIAnimator::Own::do_assign>(table, "XIIIAnimator::do_assign", {{"hooligans", 0x458530}});
    add<&XIIIAnimator::Own::do_free>(table, "XIIIAnimator::do_free", {{"hooligans", 0x458590, 0x436d40}});
    add<&XIIIAnimator::Own::do_clear>(table, "XIIIAnimator::do_clear", {{"hooligans", 0x4585a0}});
    add<&XIIIAnimator::Own::do_timer>(table, "XIIIAnimator::do_timer", {{"hooligans", 0x4589f0}});
    add<&XIIIAnimator::Own::update_timer>(table, "XIIIAnimator::update_timer", {{"hooligans", 0x458a10}});
    add<&XIIIAnimator::Own::set_animating>(table, "XIIIAnimator::set_animating", {{"hooligans", 0x458b50}});
    add<&XIIIAnimator::Own::do_select_frame>(table, "XIIIAnimator::do_select_frame", {{"hooligans", 0x458b60}});
    add<&XIIIAnimator::Own::do_animate_frame>(table, "XIIIAnimator::do_animate_frame", {{"hooligans", 0x458cc0}});
    add<&XIIIAnimator::Own::do_start>(table, "XIIIAnimator::do_start", {{"hooligans", 0x458dd0}});
    add<&XIIIAnimator::Own::do_stop>(table, "XIIIAnimator::do_stop", {{"hooligans", 0x458f70}});
    add<&XIIIAnimator::Own::do_pause>(table, "XIIIAnimator::do_pause", {{"hooligans", 0x4590e0}});
    add<&XIIIAnimator::Own::do_resume>(table, "XIIIAnimator::do_resume", {{"hooligans", 0x459190}});
    add<&XIIIAnimator::timer>(table, "XIIIAnimator::timer", {{"hooligans", 0x458a40}});
    add<&XIIIAnimator::select_frame>(table, "XIIIAnimator::select_frame", {{"hooligans", 0x458b80}});
    add<&XIIIAnimator::animate_frame>(table, "XIIIAnimator::animate_frame", {{"hooligans", 0x458ce0}});
    add<&XIIIAnimator::start_animation>(table, "XIIIAnimator::start_animation", {{"hooligans", 0x458df0}});
    add<&XIIIAnimator::stop_animation>(table, "XIIIAnimator::stop_animation", {{"hooligans", 0x458f90}});
    add<&XIIIAnimator::pause_animation>(table, "XIIIAnimator::pause_animation", {{"hooligans", 0x459100}});
    add<&XIIIAnimator::resume_animation>(table, "XIIIAnimator::resume_animation", {{"hooligans", 0x4591b0}});
    add<&XIIIAnimator::prevent_animation>(table, "XIIIAnimator::prevent_animation", {{"hooligans", 0x459240}});
    add<&XIIIAnimator::force_animation>(table, "XIIIAnimator::force_animation", {{"hooligans", 0x4593a0}});
    // XIIILevel
    add<&SavedGraphic::Own::free>(table, "SavedGraphic::free", {{"hooligans", 0x456bd0}});
    add<&create_saved_graphic>(table, "SavedGraphics::create_node", {{"hooligans", 0x456c30}});
    add<&construct_level>(table, "XIIILevel::XIIILevel", {{"hooligans", 0x456cb0}});
    add<&create_level, Cdecl>(table, "XIIILevel::create", {{"hooligans", 0x451d50}});
    add<&preload_level>(table, "XIIILevel::preload", {{"hooligans", 0x457770}});
    add<&XIIILevel::Own::do_free>(table, "XIIILevel::do_free", {{"hooligans", 0x456dc0}});
    add<&XIIILevel::Own::do_clear>(table, "XIIILevel::do_clear", {{"hooligans", 0x456e30}});
    add<&XIIILevel::Own::do_populate>(table, "XIIILevel::do_populate", {{"hooligans", 0x456f90}});
    add<&XIIILevel::Own::create_sound_source>(table, "XIIILevel::create_sound_source", {{"hooligans", 0x456ed0}});
    add<&XIIILevel::Own::create_movie_source>(table, "XIIILevel::create_movie_source", {{"hooligans", 0x456f30}});
    add<&XIIILevel::Own::create_loader_button>(table, "XIIILevel::create_loader_button", {{"hooligans", 0x457040}});
    add<&XIIILevel::Own::create_gauge>(table, "XIIILevel::create_gauge", {{"hooligans", 0x4570a0}});
    add<&XIIILevel::Own::do_store_memory>(table, "XIIILevel::do_store_memory", {{"hooligans", 0x457100}});
    add<&XIIILevel::Own::do_restore_memory>(table, "XIIILevel::do_restore_memory", {{"hooligans", 0x457320}});
    add<&XIIILevel::Own::debug_dump>(table, "XIIILevel::debug_dump", {{"hooligans", 0x457480}});
    add<&XIIILevel::Own::can_start>(table, "XIIILevel::can_start", {{"hooligans", 0x4575a0}});
    add<&XIIILevel::Own::do_animate_frame>(table, "XIIILevel::do_animate_frame", {{"hooligans", 0x4575d0}});
    add<&XIIILevel::Own::has_controls>(table, "XIIILevel::has_controls", {{"hooligans", 0x457660}});
    add<&XIIILevel::Own::unload_sources>(table, "XIIILevel::unload_sources", {{"hooligans", 0x4576b0}});
    add<&XIIILevel::Own::clear_sources>(table, "XIIILevel::clear_sources", {{"hooligans", 0x4576d0}});
    add<&XIIILevel::Own::mark_sources>(table, "XIIILevel::mark_sources", {{"hooligans", 0x4576f0}});
    add<&XIIILevel::Own::unmark_sources>(table, "XIIILevel::unmark_sources", {{"hooligans", 0x457710}});
    add<&XIIILevel::Own::destroy_marked_sources>(table, "XIIILevel::destroy_marked_sources", {{"hooligans", 0x457730}});
    add<&XIIILevel::Own::load_sources>(table, "XIIILevel::load_sources", {{"hooligans", 0x457750}});
    add<&XIIILevel::Own::preload_with_button>(table, "XIIILevel::preload_with_button", {{"hooligans", 0x457b50}});
    add<&XIIILevel::Own::preload_at>(table, "XIIILevel::preload_at", {{"hooligans", 0x457bb0}});
    add<&XIIILevel::Own::preload_with_picture>(table, "XIIILevel::preload_with_picture", {{"hooligans", 0x457c00}});
    add<&XIIILevel::Own::generate_source>(table, "XIIILevel::generate_source", {{"hooligans", 0x457c40}});
    add<&XIIILevel::Own::can_leave>(table, "XIIILevel::can_leave", {{"hooligans", 0x457f20}});
    add<&XIIILevel::Own::set_can_leave>(table, "XIIILevel::set_can_leave", {{"hooligans", 0x457f30}});
    add<&XIIILevel::Own::set_leave_mode>(table, "XIIILevel::set_leave_mode", {{"hooligans", 0x457f40}, {"logix", 0x1001f5a0}});
    add<&XIIILevel::Own::on_freeze>(table, "XIIILevel::on_freeze", {{"hooligans", 0x457f50}});
    add<&XIIILevel::Own::on_pause>(table, "XIIILevel::on_pause", {{"hooligans", 0x457f60}});
    add<&XIIILevel::Own::on_resume>(table, "XIIILevel::on_resume", {{"hooligans", 0x457fc0}});
    add<&XIIILevel::Own::on_start>(table, "XIIILevel::on_start", {{"hooligans", 0x458040}});
    add<&XIIILevel::Own::do_timer>(table, "XIIILevel::do_timer", {{"hooligans", 0x458050}});
    add<&XIIILevel::Own::do_update_audio>(table, "XIIILevel::do_update_audio", {{"hooligans", 0x4580a0}});
    add<&XIIILevel::Own::play_audio>(table, "XIIILevel::play_audio", {{"hooligans", 0x4581b0}});
    add<&XIIILevel::Own::stop_audio>(table, "XIIILevel::stop_audio", {{"hooligans", 0x458290}});
    add<&XIIILevel::Own::pause_audio>(table, "XIIILevel::pause_audio", {{"hooligans", 0x458350}});
    add<&XIIILevel::Own::resume_audio>(table, "XIIILevel::resume_audio", {{"hooligans", 0x458400}});
    add<&XIIILevel::store_memory>(table, "XIIILevel::store_memory", {{"hooligans", 0x457260}});
    add<&XIIILevel::restore_memory>(table, "XIIILevel::restore_memory", {{"hooligans", 0x4573c0}});
    // XIIIEngine
    add<&construct_engine>(table, "XIIIEngine::XIIIEngine", {{"hooligans", 0x451150}});
    add<&destroy_engine, Cdecl>(table, "destroy_engine", {{"hooligans", 0x450f10}});
    add<&engine_timer, Cdecl>(table, "engine_timer", {{"hooligans", 0x4510d0}});
    add<&engine_can_terminate, Cdecl>(table, "engine_can_terminate", {{"hooligans", 0x451100}});
    add<&engine_store_memory, Cdecl>(table, "engine_store_memory", {{"hooligans", 0x451110}});
    add<&engine_restore_memory, Cdecl>(table, "engine_restore_memory", {{"hooligans", 0x451130}});
    add<&fill_application_data, Cdecl>(table, "fill_application_data", {{"hooligans", 0x450eb0}});
    add<&populate_list, Cdecl>(table, "populate_list", {{"hooligans", 0x450ef0}});
    add<&get_mouse_position>(table, "XIIIEngine::get_mouse_position", {{"hooligans", 0x4524a0}});
    add<&engine_event<XIIIEngine::kKeyDown>, Cdecl>(table, "engine_event KeyDown", {{"hooligans", 0x450f30}});
    add<&XIIIEngine::Own::on_event<XIIIEngine::kKeyDown>>(table, "XIIIEngine::on_event KeyDown", {{"hooligans", 0x4531b0}});
    add<&engine_event<XIIIEngine::kKeyUp>, Cdecl>(table, "engine_event KeyUp", {{"hooligans", 0x450f50}});
    add<&XIIIEngine::Own::on_event<XIIIEngine::kKeyUp>>(table, "XIIIEngine::on_event KeyUp", {{"hooligans", 0x453290}});
    add<&engine_event<XIIIEngine::kKeyPress>, Cdecl>(table, "engine_event KeyPress", {{"hooligans", 0x450f70}});
    add<&XIIIEngine::Own::on_event<XIIIEngine::kKeyPress>>(table, "XIIIEngine::on_event KeyPress", {{"hooligans", 0x453370}});
    add<&engine_event<XIIIEngine::kMouseClick>, Cdecl>(table, "engine_event MouseClick", {{"hooligans", 0x450f90}});
    add<&XIIIEngine::Own::on_event<XIIIEngine::kMouseClick>>(table, "XIIIEngine::on_event MouseClick", {{"hooligans", 0x453450}});
    add<&engine_event<XIIIEngine::kMouseDoubleClick>, Cdecl>(table, "engine_event MouseDoubleClick", {{"hooligans", 0x450fb0}});
    add<&XIIIEngine::Own::on_event<XIIIEngine::kMouseDoubleClick>>(table, "XIIIEngine::on_event MouseDoubleClick", {{"hooligans", 0x453550}});
    add<&engine_event<XIIIEngine::kMouseDown>, Cdecl>(table, "engine_event MouseDown", {{"hooligans", 0x450fd0}});
    add<&XIIIEngine::Own::on_event<XIIIEngine::kMouseDown>>(table, "XIIIEngine::on_event MouseDown", {{"hooligans", 0x453650}});
    add<&engine_event<XIIIEngine::kMouseUp>, Cdecl>(table, "engine_event MouseUp", {{"hooligans", 0x450ff0}});
    add<&XIIIEngine::Own::on_event<XIIIEngine::kMouseUp>>(table, "XIIIEngine::on_event MouseUp", {{"hooligans", 0x453750}});
    add<&engine_event<XIIIEngine::kMouseMove>, Cdecl>(table, "engine_event MouseMove", {{"hooligans", 0x451010}});
    add<&XIIIEngine::Own::on_event<XIIIEngine::kMouseMove>>(table, "XIIIEngine::on_event MouseMove", {{"hooligans", 0x453850}});
    add<&engine_event<XIIIEngine::kMouseEnter>, Cdecl>(table, "engine_event MouseEnter", {{"hooligans", 0x451030}});
    add<&XIIIEngine::Own::on_event<XIIIEngine::kMouseEnter>>(table, "XIIIEngine::on_event MouseEnter", {{"hooligans", 0x453950}});
    add<&engine_event<XIIIEngine::kMouseLeave>, Cdecl>(table, "engine_event MouseLeave", {{"hooligans", 0x451050}});
    add<&XIIIEngine::Own::on_event<XIIIEngine::kMouseLeave>>(table, "XIIIEngine::on_event MouseLeave", {{"hooligans", 0x453a50}});
    add<&engine_event<XIIIEngine::kJoyDown>, Cdecl>(table, "engine_event JoyDown", {{"hooligans", 0x451070}});
    add<&XIIIEngine::Own::on_event<XIIIEngine::kJoyDown>>(table, "XIIIEngine::on_event JoyDown", {{"hooligans", 0x453b30}});
    add<&engine_event<XIIIEngine::kJoyUp>, Cdecl>(table, "engine_event JoyUp", {{"hooligans", 0x451090}});
    add<&XIIIEngine::Own::on_event<XIIIEngine::kJoyUp>>(table, "XIIIEngine::on_event JoyUp", {{"hooligans", 0x453c30}});
    add<&engine_event<XIIIEngine::kJoyMove>, Cdecl>(table, "engine_event JoyMove", {{"hooligans", 0x4510b0}});
    add<&XIIIEngine::Own::on_event<XIIIEngine::kJoyMove>>(table, "XIIIEngine::on_event JoyMove", {{"hooligans", 0x453d30}});
    add<&XIIIEngine::Own::set_color<0>>(table, "XIIIEngine::set_color 0", {{"hooligans", 0x4520b0}});
    add<&XIIIEngine::Own::set_color<1>>(table, "XIIIEngine::set_color 1", {{"hooligans", 0x4520d0}});
    add<&XIIIEngine::Own::set_color<2>>(table, "XIIIEngine::set_color 2", {{"hooligans", 0x4520f0}});
    add<&XIIIEngine::Own::set_color<3>>(table, "XIIIEngine::set_color 3", {{"hooligans", 0x452110}});
    add<&XIIIEngine::Own::set_color<4>>(table, "XIIIEngine::set_color 4", {{"hooligans", 0x452130}});
    add<&XIIIEngine::Own::set_color<5>>(table, "XIIIEngine::set_color 5", {{"hooligans", 0x452150}});
    add<&XIIIEngine::Own::set_color<6>>(table, "XIIIEngine::set_color 6", {{"hooligans", 0x452170}});
    add<&XIIIEngine::Own::set_color<7>>(table, "XIIIEngine::set_color 7", {{"hooligans", 0x452190}});
    add<&XIIIEngine::Own::do_free>(table, "XIIIEngine::do_free", {{"hooligans", 0x451930}});
    add<&XIIIEngine::Own::do_abort_reference_to>(table, "XIIIEngine::do_abort_reference_to", {{"hooligans", 0x4519c0}});
    add<&XIIIEngine::Own::debug_dump>(table, "XIIIEngine::debug_dump", {{"hooligans", 0x451a00}});
    add<&XIIIEngine::Own::set_generating>(table, "XIIIEngine::set_generating", {{"hooligans", 0x451e30}});
    add<&XIIIEngine::Own::set_loading>(table, "XIIIEngine::set_loading", {{"hooligans", 0x451e40}});
    add<&XIIIEngine::Own::set_post_populate>(table, "XIIIEngine::set_post_populate", {{"hooligans", 0x451e50}});
    add<&XIIIEngine::Own::select_level>(table, "XIIIEngine::select_level", {{"hooligans", 0x451e60}});
    add<&XIIIEngine::Own::set_frames_per_pulse>(table, "XIIIEngine::set_frames_per_pulse", {{"hooligans", 0x451e90}});
    add<&XIIIEngine::Own::set_pulse_duration>(table, "XIIIEngine::set_pulse_duration", {{"hooligans", 0x451f00}});
    add<&XIIIEngine::Own::set_transparent_color>(table, "XIIIEngine::set_transparent_color", {{"hooligans", 0x451f40}});
    add<&XIIIEngine::Own::set_nonnegative_option>(table, "XIIIEngine::set_nonnegative_option", {{"hooligans", 0x451f60}});
    add<&XIIIEngine::Own::set_bevel_width>(table, "XIIIEngine::set_bevel_width", {{"hooligans", 0x451f80}});
    add<&XIIIEngine::Own::set_bevel_style>(table, "XIIIEngine::set_bevel_style", {{"hooligans", 0x451fb0}});
    add<&XIIIEngine::Own::load_file_icons>(table, "XIIIEngine::load_file_icons", {{"hooligans", 0x451fc0}});
    add<&XIIIEngine::Own::do_select_frame>(table, "XIIIEngine::do_select_frame", {{"hooligans", 0x4521b0}});
    add<&XIIIEngine::Own::do_animate_frame>(table, "XIIIEngine::do_animate_frame", {{"hooligans", 0x4521c0}});
    add<&XIIIEngine::Own::do_start>(table, "XIIIEngine::do_start", {{"hooligans", 0x4521d0}});
    add<&XIIIEngine::Own::do_stop>(table, "XIIIEngine::do_stop", {{"hooligans", 0x452210}});
    add<&XIIIEngine::Own::do_pause>(table, "XIIIEngine::do_pause", {{"hooligans", 0x452240}});
    add<&XIIIEngine::Own::do_resume>(table, "XIIIEngine::do_resume", {{"hooligans", 0x452270}});
    add<&XIIIEngine::Own::can_terminate>(table, "XIIIEngine::can_terminate", {{"hooligans", 0x4522a0}});
    add<&XIIIEngine::Own::set_mouse>(table, "XIIIEngine::set_mouse", {{"hooligans", 0x452350}});
    add<&XIIIEngine::Own::set_font>(table, "XIIIEngine::set_font", {{"hooligans", 0x4524c0}});
    add<&XIIIEngine::Own::set_system_font>(table, "XIIIEngine::set_system_font", {{"hooligans", 0x452510}});
    add<&XIIIEngine::Own::create_system_font>(table, "XIIIEngine::create_system_font", {{"hooligans", 0x452540}});
    add<&XIIIEngine::Own::do_populate>(table, "XIIIEngine::do_populate", {{"hooligans", 0x453e30}});
    add<&XIIIEngine::Own::select>(table, "XIIIEngine::select", {{"hooligans", 0x453e60}});
    add<&XIIIEngine::Own::animate>(table, "XIIIEngine::animate", {{"hooligans", 0x4544d0}});
    add<&XIIIEngine::Own::set_printing>(table, "XIIIEngine::set_printing", {{"hooligans", 0x4546c0}});
    add<&XIIIEngine::Own::do_timer>(table, "XIIIEngine::do_timer", {{"hooligans", 0x4546d0}});
    add<&XIIIEngine::debug_system>(table, "XIIIEngine::debug_system", {{"hooligans", 0x451bb0}});
    add<&XIIIEngine::debug_and_exit>(table, "XIIIEngine::debug_and_exit", {{"hooligans", 0x4522d0}});
    add<&XIIIEngine::show_picture>(table, "XIIIEngine::show_picture", {{"hooligans", 0x451db0}});
    add<&XIIIEngine::add_mouse>(table, "XIIIEngine::add_mouse", {{"hooligans", 0x4523b0}});
    add<&XIIIEngine::first_mouse>(table, "XIIIEngine::first_mouse", {{"hooligans", 0x4523f0}});
    add<&XIIIEngine::show_cursor>(table, "XIIIEngine::show_cursor", {{"hooligans", 0x452400}});
    add<&XIIIEngine::hide_cursor>(table, "XIIIEngine::hide_cursor", {{"hooligans", 0x452450}});
    add<&XIIIEngine::set_cursor_count>(table, "XIIIEngine::set_cursor_count", {{"hooligans", 0x452470}});
    add<&XIIIEngine::finish_populate>(table, "XIIIEngine::finish_populate", {{"hooligans", 0x454340}});
    add<&XIIIEngine::retire>(table, "XIIIEngine::retire", {{"hooligans", 0x454830}});
    add<&XIIIAnimator::start_animation>(table, "XIIIEngine::do_activate", {{"hooligans", 0x453e50}});
    // XIIIMediaNode
    add<&construct_media_node>(table, "XIIIMediaNode::XIIIMediaNode", {{"hooligans", 0x45a320}});
    add<&create_media_node, Cdecl>(table, "XIIIMediaNode::create", {{"hooligans", 0x45a3a0}});
    add<&XIIIMediaNode::Own::do_free>(table, "XIIIMediaNode::do_free", {{"hooligans", 0x45a380}});
    add<&XIIIMediaNode::Own::set_data>(table, "XIIIMediaNode::set_data", {{"hooligans", 0x45a8c0}});
    add<&XIIIMediaNode::Own::set_repeats>(table, "XIIIMediaNode::set_repeats", {{"hooligans", 0x45a900}});
    add<&XIIIMediaNode::Own::set_started>(table, "XIIIMediaNode::set_started", {{"hooligans", 0x45a920}});
    add<&XIIIMediaNode::Own::can_play>(table, "XIIIMediaNode::can_play", {{"hooligans", 0x45a960}});
    add<&XIIIMediaNode::Own::can_stop>(table, "XIIIMediaNode::can_stop", {{"hooligans", 0x45aa50}});
    add<&XIIIMediaNode::Own::can_pause>(table, "XIIIMediaNode::can_pause", {{"hooligans", 0x45ab30}});
    add<&XIIIMediaNode::Own::can_resume>(table, "XIIIMediaNode::can_resume", {{"hooligans", 0x45ac10}});
    add<&XIIIMediaNode::Own::get_position>(table, "XIIIMediaNode::get_position", {{"hooligans", 0x45ace0, 0x49c070}});
    add<&XIIIMediaNode::Own::do_set_position>(table, "XIIIMediaNode::do_set_position", {{"hooligans", 0x45ad90}});
    add<&XIIIMediaNode::Own::do_check>(table, "XIIIMediaNode::do_check", {{"hooligans", 0x45b0a0}});
    add<&XIIIMediaNode::is_playing>(table, "XIIIMediaNode::is_playing", {{"hooligans", 0x45a940}});
    add<&XIIIMediaNode::play>(table, "XIIIMediaNode::play", {{"hooligans", 0x45a970}});
    add<&XIIIMediaNode::stop>(table, "XIIIMediaNode::stop", {{"hooligans", 0x45aa60}});
    add<&XIIIMediaNode::pause>(table, "XIIIMediaNode::pause", {{"hooligans", 0x45ab40}});
    add<&XIIIMediaNode::resume>(table, "XIIIMediaNode::resume", {{"hooligans", 0x45ac20}});
    add<&XIIIMediaNode::position>(table, "XIIIMediaNode::position", {{"hooligans", 0x45acf0}});
    add<&XIIIMediaNode::set_position>(table, "XIIIMediaNode::set_position", {{"hooligans", 0x45ada0}});
    add<&XIIIMediaNode::size>(table, "XIIIMediaNode::size", {{"hooligans", 0x45ae40}});
    add<&XIIIMediaNode::set_volume>(table, "XIIIMediaNode::set_volume", {{"hooligans", 0x45aed0}});
    add<&XIIIMediaNode::set_pan>(table, "XIIIMediaNode::set_pan", {{"hooligans", 0x45af70}});
    add<&XIIIMediaNode::update>(table, "XIIIMediaNode::update", {{"hooligans", 0x45b010}});
    add<&XIIIMediaNode::check>(table, "XIIIMediaNode::check", {{"hooligans", 0x45b170}});
    add<&XIIIMediaNode::perform>(table, "XIIIMediaNode::perform", {{"hooligans", 0x45b200}});
    add<&MediaList::update>(table, "MediaList::update", {{"hooligans", 0x466090}});
    add<&MediaList::check>(table, "MediaList::check", {{"hooligans", 0x4660b0}});
    add<&MediaList::stop>(table, "MediaList::stop", {{"hooligans", 0x4660d0}});
    add<&MediaList::freeze>(table, "MediaList::freeze", {{"hooligans", 0x466100}});
    add<&MediaList::unfreeze>(table, "MediaList::unfreeze", {{"hooligans", 0x466140}});
    // XIIICommandNode, XIIICommandList
    add<&construct_command_node>(table, "XIIICommandNode::XIIICommandNode", {{"hooligans", 0x4597a0}});
    add<&create_command_node>(table, "XIIICommandList::create_node", {{"hooligans", 0x45a070}});
    add<&construct_command_list>(table, "XIIICommandList::XIIICommandList", {{"hooligans", 0x45a000}});
    add<&XIIICommandNode::Own::do_execute>(table, "XIIICommandNode::do_execute", {{"hooligans", 0x459810}});
    add<&XIIICommandNode::Own::define_user>(table, "XIIICommandNode::define_user", {{"hooligans", 0x459b60}});
    add<&XIIICommandNode::Own::define_terminate>(table, "XIIICommandNode::define_terminate", {{"hooligans", 0x459b80}});
    add<&XIIICommandNode::Own::do_terminate>(table, "XIIICommandNode::do_terminate", {{"hooligans", 0x459ba0}});
    add<&XIIICommandNode::Own::define_sequence>(table, "XIIICommandNode::define_sequence", {{"hooligans", 0x459bb0}});
    add<&XIIICommandNode::Own::do_sequence>(table, "XIIICommandNode::do_sequence", {{"hooligans", 0x459be0}});
    add<&XIIICommandNode::Own::set_sequence>(table, "XIIICommandNode::set_sequence", {{"hooligans", 0x445f60}});
    add<&XIIICommandNode::Own::set_sprite>(table, "XIIICommandNode::set_sprite", {{"hooligans", 0x459c00}});
    add<&XIIICommandNode::Own::define_sprite>(table, "XIIICommandNode::define_sprite", {{"hooligans", 0x459c20}});
    add<&XIIICommandNode::Own::do_sprite>(table, "XIIICommandNode::do_sprite", {{"hooligans", 0x459c60}});
    add<&XIIICommandNode::Own::set_motion>(table, "XIIICommandNode::set_motion", {{"hooligans", 0x459c90}});
    add<&XIIICommandNode::Own::define_motion>(table, "XIIICommandNode::define_motion", {{"hooligans", 0x459cc0}});
    add<&XIIICommandNode::Own::do_motion>(table, "XIIICommandNode::do_motion", {{"hooligans", 0x459d00}});
    add<&XIIICommandNode::Own::set_media>(table, "XIIICommandNode::set_media", {{"hooligans", 0x459d40}});
    add<&XIIICommandNode::Own::set_action>(table, "XIIICommandNode::set_action", {{"hooligans", 0x459d50}});
    add<&XIIICommandNode::Own::define_media>(table, "XIIICommandNode::define_media", {{"hooligans", 0x459d60}});
    add<&XIIICommandNode::Own::do_media>(table, "XIIICommandNode::do_media", {{"hooligans", 0x459dc0}});
    add<&XIIICommandNode::Own::set_cell>(table, "XIIICommandNode::set_cell", {{"hooligans", 0x459de0}});
    add<&XIIICommandNode::Own::set_control>(table, "XIIICommandNode::set_control", {{"hooligans", 0x459df0}});
    add<&XIIICommandNode::Own::do_print>(table, "XIIICommandNode::do_print", {{"hooligans", 0x459e00}});
    add<&XIIICommandNode::Own::define_print>(table, "XIIICommandNode::define_print", {{"hooligans", 0x459ee0}});
    add<&XIIICommandNode::execute>(table, "XIIICommandNode::execute", {{"hooligans", 0x459880}});
    add<&XIIICommandList::Own::do_detach>(table, "XIIICommandList::do_detach", {{"hooligans", 0x45a050}});
    add<&XIIICommandList::Own::set_once>(table, "XIIICommandList::set_once", {{"hooligans", 0x45a0d0}});
    add<&XIIICommandList::check>(table, "XIIICommandList::check", {{"hooligans", 0x45a0e0}});
    add<&XIIICommandList::rewind>(table, "XIIICommandList::rewind", {{"hooligans", 0x45a210}});
    add<&XIIICommandList::add_user>(table, "XIIICommandList::add_user", {{"hooligans", 0x45a220}});
    add<&XIIICommandList::add_print>(table, "XIIICommandList::add_print", {{"hooligans", 0x45a280}});
    // XIIICell
    add<&construct_cell>(table, "XIIICell::XIIICell", {{"hooligans", 0x45b280}});
    add<&create_cell, Cdecl>(table, "XIIICell::create", {{"hooligans", 0x456fe0, 0x457540}});
    add<&XIIICell::Own::do_free>(table, "XIIICell::do_free", {{"hooligans", 0x45b360}});
    add<&XIIICell::Own::do_clear>(table, "XIIICell::do_clear", {{"hooligans", 0x45b3a0}});
    add<&XIIICell::Own::do_abort_reference_to>(table, "XIIICell::do_abort_reference_to", {{"hooligans", 0x45b3d0}});
    add<&XIIICell::Own::do_attach>(table, "XIIICell::do_attach", {{"hooligans", 0x45b400}});
    add<&XIIICell::Own::create_node>(table, "XIIICell::create_node", {{"hooligans", 0x45b470, 0x4611a0, 0x46ed20}});
    add<&XIIICell::Own::load>(table, "XIIICell::load", {{"hooligans", 0x45b4d0}});
    add<&XIIICell::Own::do_unload>(table, "XIIICell::do_unload", {{"hooligans", 0x45b510}});
    add<&XIIICell::Own::set_bounds>(table, "XIIICell::set_bounds", {{"hooligans", 0x45b560}});
    add<&XIIICell::Own::set_virtual_size>(table, "XIIICell::set_virtual_size", {{"hooligans", 0x45b630}});
    add<&XIIICell::Own::scroll_to>(table, "XIIICell::scroll_to", {{"hooligans", 0x45b670}});
    add<&XIIICell::Own::do_activate>(table, "XIIICell::do_activate", {{"hooligans", 0x45b800}});
    add<&XIIICell::Own::do_select_frame>(table, "XIIICell::do_select_frame", {{"hooligans", 0x45b870, 0x40d110}});
    add<&XIIICell::Own::can_start>(table, "XIIICell::can_start", {{"hooligans", 0x45b890}});
    add<&XIIICell::Own::do_start>(table, "XIIICell::do_start", {{"hooligans", 0x45b8f0}});
    add<&XIIICell::Own::do_stop>(table, "XIIICell::do_stop", {{"hooligans", 0x45b960}});
    add<&XIIICell::Own::get_focus>(table, "XIIICell::get_focus", {{"hooligans", 0x45bba0}});
    add<&XIIICell::Own::get_first_focus>(table, "XIIICell::get_first_focus", {{"hooligans", 0x45bbd0}});
    add<&XIIICell::Own::get_last_focus>(table, "XIIICell::get_last_focus", {{"hooligans", 0x45bd20}});
    add<&XIIICell::Own::get_previous_focus>(table, "XIIICell::get_previous_focus", {{"hooligans", 0x45bda0}});
    add<&XIIICell::Own::get_next_focus>(table, "XIIICell::get_next_focus", {{"hooligans", 0x45bfd0}});
    add<&XIIICell::move_to>(table, "XIIICell::move_to", {{"hooligans", 0x45b540}});
    add<&XIIICell::add_sprite>(table, "XIIICell::add_sprite", {{"hooligans", 0x45b7d0}});
    add<&XIIICell::disable_all>(table, "XIIICell::disable_all", {{"hooligans", 0x45b9e0}});
    add<&XIIICell::enable_all>(table, "XIIICell::enable_all", {{"hooligans", 0x45ba90}});
    add<&XIIICell::focus_first>(table, "XIIICell::focus_first", {{"hooligans", 0x45bc50}});
    add<&XIIICell::focus_previous>(table, "XIIICell::focus_previous", {{"hooligans", 0x45beb0}});
    add<&XIIICell::focus_next>(table, "XIIICell::focus_next", {{"hooligans", 0x45c0e0}});
    add<&XIIICell::leave_all>(table, "XIIICell::leave_all", {{"hooligans", 0x45c200}});
    add<&XIIICell::print>(table, "XIIICell::print", {{"hooligans", 0x45c250}});
    // XIIIPage and XIIIComplexControl
    add<&construct_complex_control>(table, "XIIIComplexControl::XIIIComplexControl", {{"hooligans", 0x45d660}});
    add<&construct_page>(table, "XIIIPage::XIIIPage", {{"hooligans", 0x45c330}});
    add<&XIIIComplexControl::Own::do_clear>(table, "XIIIComplexControl::do_clear", {{"hooligans", 0x45d6c0}});
    add<&XIIIComplexControl::Own::do_abort_reference_to>(table, "XIIIComplexControl::do_abort_reference_to", {{"hooligans", 0x45d6f0}});
    add<&XIIIPage::Own::do_clear>(table, "XIIIPage::do_clear", {{"hooligans", 0x45c3d0}});
    add<&XIIIPage::Own::do_abort_reference_to>(table, "XIIIPage::do_abort_reference_to", {{"hooligans", 0x45c430}});
    add<&XIIIPage::Own::set_paper>(table, "XIIIPage::set_paper", {{"hooligans", 0x45c470}});
    add<&XIIIPage::Own::set_up_horizontal_bar>(table, "XIIIPage::set_up_horizontal_bar", {{"hooligans", 0x45c4a0}});
    add<&XIIIPage::Own::set_up_vertical_bar>(table, "XIIIPage::set_up_vertical_bar", {{"hooligans", 0x45c4f0}});
    add<&XIIIPage::Own::scroll_horizontal>(table, "XIIIPage::scroll_horizontal", {{"hooligans", 0x45c540}});
    add<&XIIIPage::Own::scroll_vertical>(table, "XIIIPage::scroll_vertical", {{"hooligans", 0x45c570}});
    add<&XIIIPage::Own::set_font>(table, "XIIIPage::set_font", {{"hooligans", 0x45c5a0}});
    add<&XIIIPage::Own::set_x>(table, "XIIIPage::set_x", {{"hooligans", 0x45c5c0}});
    add<&XIIIPage::Own::set_y>(table, "XIIIPage::set_y", {{"hooligans", 0x45c5d0}});
    add<&XIIIPage::Own::set_text_width>(table, "XIIIPage::set_text_width", {{"hooligans", 0x45c5e0}});
    add<&XIIIPage::Own::set_text_height>(table, "XIIIPage::set_text_height", {{"hooligans", 0x45c680}});
    add<&XIIIPage::Own::set_margin>(table, "XIIIPage::set_margin", {{"hooligans", 0x45c720}});
    add<&XIIIPage::Own::set_lines>(table, "XIIIPage::set_lines", {{"hooligans", 0x45c740}});
    add<&XIIIPage::Own::set_tabulator>(table, "XIIIPage::set_tabulator", {{"hooligans", 0x45c7e0}});
    add<&XIIIPage::Own::set_proportional>(table, "XIIIPage::set_proportional", {{"hooligans", 0x45c800}});
    add<&XIIIPage::Own::set_wrap>(table, "XIIIPage::set_wrap", {{"hooligans", 0x45c810}});
    add<&XIIIPage::Own::create_paper>(table, "XIIIPage::create_paper", {{"hooligans", 0x45c8b0}});
    add<&XIIIPage::Own::is_part_of_word>(table, "XIIIPage::is_part_of_word", {{"hooligans", 0x45cd70}});
    add<&XIIIPage::Own::has_letter>(table, "XIIIPage::has_letter", {{"hooligans", 0x45cdd0}});
    add<&XIIIPage::Own::next_x>(table, "XIIIPage::next_x", {{"hooligans", 0x45ce20}});
    add<&XIIIPage::Own::goes_over>(table, "XIIIPage::goes_over", {{"hooligans", 0x45ce70}});
    add<&XIIIPage::Own::print_letter>(table, "XIIIPage::print_letter", {{"hooligans", 0x45cec0}});
    add<&XIIIPage::Own::print_space>(table, "XIIIPage::print_space", {{"hooligans", 0x45cf80}});
    add<&XIIIPage::Own::print_tabulator>(table, "XIIIPage::print_tabulator", {{"hooligans", 0x45cff0}});
    add<&XIIIPage::Own::line_feed>(table, "XIIIPage::line_feed", {{"hooligans", 0x45d070}});
    add<&XIIIPage::Own::new_line>(table, "XIIIPage::new_line", {{"hooligans", 0x45d0a0}});
    add<&XIIIPage::Own::put_character>(table, "XIIIPage::put_character", {{"hooligans", 0x45d0e0}});
    add<&XIIIPage::Own::print>(table, "XIIIPage::print", {{"hooligans", 0x45d180}});
    add<&XIIIPage::Own::print_escaped>(table, "XIIIPage::print_escaped", {{"hooligans", 0x45d1f0}});
    add<&XIIIPage::Own::print_words>(table, "XIIIPage::print_words", {{"hooligans", 0x45d2d0}});
    add<&XIIIPage::Own::print_centered>(table, "XIIIPage::print_centered", {{"hooligans", 0x45d460}});
    add<&XIIIPage::Own::clear_paper>(table, "XIIIPage::clear_paper", {{"hooligans", 0x45d5f0}});
    add<&XIIIPage::begin>(table, "XIIIPage::begin", {{"hooligans", 0x45c820}});
    add<&XIIIPage::set_new_paper>(table, "XIIIPage::set_new_paper", {{"hooligans", 0x45c8e0}});
    add<&XIIIPage::set_background_file>(table, "XIIIPage::set_background_file", {{"hooligans", 0x45c940}});
    add<&XIIIPage::finish>(table, "XIIIPage::finish", {{"hooligans", 0x45ca60}});
    add<&XIIIPage::create>(table, "XIIIPage::create", {{"hooligans", 0x45cab0}});
    add<&XIIIPage::create_black>(table, "XIIIPage::create_black", {{"hooligans", 0x45cc10}});
    add<&XIIIPage::create_from_picture>(table, "XIIIPage::create_from_picture", {{"hooligans", 0x45cc50}});
    // Resources of a mission
    add<&create_selection_resource, Cdecl>(table, "create_selection_resource", {{"hooligans", 0x445000}});
    add<&create_gore_resource_set, Cdecl>(table, "create_gore_resource_set", {{"hooligans", 0x4457d0}});
    add<&create_thing_resource, Cdecl>(table, "create_thing_resource", {{"hooligans", 0x445cd0}});
    add<&create_graphic_file_resource, Cdecl>(table, "create_graphic_file_resource", {{"hooligans", 0x446650}});
    add<&create_sound_file_resource, Cdecl>(table, "create_sound_file_resource", {{"hooligans", 0x4469b0}});
    add<&create_graphic_file_resources, Cdecl>(table, "create_graphic_file_resources", {{"hooligans", 0x4467a0}});
    add<&create_sound_file_resources, Cdecl>(table, "create_sound_file_resources", {{"hooligans", 0x446b50}});
    add<&create_color_mask, Cdecl>(table, "create_color_mask", {{"hooligans", 0x446e90}});
    add<&create_gore_resource, Cdecl>(table, "create_gore_resource", {{"hooligans", 0x447370}});
    add<&construct_selection_mark>(table, "SelectionMark::SelectionMark", {{"hooligans", 0x445b20}});
    add<&construct_scroll_field>(table, "ScrollField::ScrollField", {{"hooligans", 0x447250}});
    add<&XIIIAnimator::prevent_animation>(table, "AppearancePart::do_populate", {{"hooligans", 0x446d60}});
    add<&SelectionResource::Own::set_steps>(table, "SelectionResource::set_steps", {{"hooligans", 0x445260}});
    add<&SelectionResource::load>(table, "SelectionResource::load", {{"hooligans", 0x445350}});
    add<&SelectionResource::circle>(table, "SelectionResource::circle", {{"hooligans", 0x445550}});
    add<&SelectionMark::Own::do_populate>(table, "SelectionMark::do_populate", {{"hooligans", 0x445b50}});
    add<&SelectionMark::Own::on_select_frame>(table, "SelectionMark::on_select_frame", {{"hooligans", 0x445c10}});
    add<&CachedSequence::Own::do_deactivate>(table, "CachedSequence::do_deactivate", {{"hooligans", 0x445660}});
    add<&CachedSequence::use>(table, "CachedSequence::use", {{"hooligans", 0x4455b0}});
    add<&CachedSequence::release>(table, "CachedSequence::release", {{"hooligans", 0x445600}});
    add<&SequenceCache::Own::do_deactivate>(table, "SequenceCache::do_deactivate", {{"hooligans", 0x445680}});
    add<&SequenceCache::Own::do_clear>(table, "SequenceCache::do_clear", {{"hooligans", 0x4457a0}});
    add<&SequenceCache::add>(table, "SequenceCache::add", {{"hooligans", 0x445690}});
    add<&SequenceCache::add_graphic>(table, "SequenceCache::add_graphic", {{"hooligans", 0x445730}});
    add<&GoreResourceSet::Own::do_deactivate>(table, "GoreResourceSet::do_deactivate", {{"hooligans", 0x445a60}});
    add<&GoreResourceSet::load>(table, "GoreResourceSet::load", {{"hooligans", 0x445870}});
    add<&GoreResourceSet::stain>(table, "GoreResourceSet::stain", {{"hooligans", 0x4459e0}});
    add<&ThingResource::Own::set_color_mode>(table, "ThingResource::set_color_mode", {{"hooligans", 0x446310}});
    add<&ThingResource::at>(table, "ThingResource::at", {{"hooligans", 0x446500}});
    add<&ThingResource::animation>(table, "ThingResource::animation", {{"hooligans", 0x446520}});
    add<&ThingResource::frames_of>(table, "ThingResource::frames_of", {{"hooligans", 0x446600}});
    add<&ThingResource::part_count>(table, "ThingResource::part_count", {{"hooligans", 0x446630}});
    add<&FileResource::Own::load_graphic>(table, "FileResource::load_graphic", {{"hooligans", 0x4466e0}});
    add<&FileResource::Own::load_sound>(table, "FileResource::load_sound", {{"hooligans", 0x446a40}});
    add<&FileResources::Own::load_size>(table, "FileResources::load_size", {{"hooligans", 0x446c40}});
    add<&FileResources::Own::save_size>(table, "FileResources::save_size", {{"hooligans", 0x446c60}});
    add<&FileResources::need_graphic>(table, "FileResources::need_graphic", {{"hooligans", 0x446910}});
    add<&FileResources::drop_graphic>(table, "FileResources::drop_graphic", {{"hooligans", 0x446980}});
    add<&FileResources::need_sound>(table, "FileResources::need_sound", {{"hooligans", 0x446c90}});
    add<&FileResources::drop_sound>(table, "FileResources::drop_sound", {{"hooligans", 0x446d00}});
    add<&ColorMask::Own::do_deactivate>(table, "ColorMask::do_deactivate", {{"hooligans", 0x447200}});
    add<&ColorMask::Own::load>(table, "ColorMask::load", {{"hooligans", 0x446f80}});
    add<&ColorMask::Own::save>(table, "ColorMask::save", {{"hooligans", 0x446fd0}});
    add<&ColorMask::paint>(table, "ColorMask::paint", {{"hooligans", 0x447040}});
    add<&Shadow::Own::do_populate>(table, "Shadow::do_populate", {{"hooligans", 0x446d90}});
    add<&ScrollField::Own::do_populate>(table, "ScrollField::do_populate", {{"hooligans", 0x4472a0}});
    add<&ScrollField::Own::on_mouse_enter>(table, "ScrollField::on_mouse_enter", {{"hooligans", 0x447310}});
    add<&ScrollField::Own::on_mouse_leave>(table, "ScrollField::on_mouse_leave", {{"hooligans", 0x447330}});
    add<&ScrollField::set_size>(table, "ScrollField::set_size", {{"hooligans", 0x4472f0}});
    // Virtual functions in which a class does nothing. Many classes share them.
    add<&Nothing<1>::call>(table, "no_action", {{"hooligans", 0x402720, 0x436b50, 0x465470}, {"xiiigame", 0x1001d1c0}});
    add<&Nothing<4>::call>(table, "no_action", {{"hooligans", 0x402730, 0x46c890}});
    add<&Nothing<5>::call>(table, "no_action", {{"hooligans", 0x402740, 0x478f00}});
    add<&Nothing<3>::call>(table, "no_action", {{"hooligans", 0x402750, 0x478f10}});
    add<&Nothing<2>::call>(table, "no_action", {{"hooligans", 0x402760, 0x45e100}});
    add<&Answer<false, 1>::call>(table, "answer_no", {{"hooligans", 0x407a20, 0x463cd0}});
    add<&Nothing<0>::call>(table, "no_action", {{"hooligans", 0x40bc30, 0x43e140}, {"xiiigame", 0x1001cf90}});
    add<&Answer<true, 1>::call>(table, "answer_yes", {{"hooligans", 0x40d780, 0x40f090}, {"xiiigame", 0x1001cf80}});
    add<&answer_zero>(table, "answer_zero", {{"hooligans", 0x430a60, 0x4504e0}});
    add<&Answer<true, 0>::call>(table, "answer_yes", {{"hooligans", 0x431f30, 0x458dc0}});
    add<&Answer<false, 3>::call>(table, "answer_no", {{"hooligans", 0x437350}});
    add<&Answer<false, 2>::call>(table, "answer_no", {{"hooligans", 0x45e0f0}});
    add<&Answer<true, 2>::call>(table, "answer_yes", {{"hooligans", 0x4636c0}});
    add<&Answer<false, 0>::call>(table, "answer_no", {{"hooligans", 0x48cd90, 0x48e050}});
    // Names of files
    add<&has_extension, Cdecl>(table, "has_extension", {{"xiiigame", 0x1001c820}});
    add<&copy_extension, Cdecl>(table, "copy_extension", {{"xiiigame", 0x1001c870}});
    add<&has_wildcards, Cdecl>(table, "has_wildcards", {{"xiiigame", 0x1001c900}});
    add<&debug_mode, Cdecl>(table, "debug_mode", {{"xiiigame", 0x1001cbc0}});
    add<&trailing_zeros, Cdecl>(table, "trailing_zeros", {{"xiiigame", 0x1001cec0}});
    add<&delete_object>(table, "Object::delete", {{"hooligans", 0x447590}, {"xiiigame", 0x1001cf30}});
    // ---- end ----
    add_schema(table);
    return table;
}
} // namespace
std::span<const port::Binding> bindings() {
    static const Table table = make_table();
    const GuestText first(""); // reserves the page of short texts before the game runs: inside a comparison it would count as a difference
    return table;
}
} // namespace hgn::base
