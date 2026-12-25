#pragma once
// Tools for the objects of the opponents, which lie in the memory of the game.
#include "base/array.h"
#include "base/debug.h"
#include "base/list.h"
#include "base/node.h"
#include "base/objects.h"
#include "base/rtti.h"
#include "base/stream.h"
#include "logic/model.h"
#include "opponents/original.h"

namespace hgn::opponents {
using logic::Numbers;
using logic::Objects;
using port::addr;
using port::Ptr;
using Object = base::XIIIObject;
using Node = base::XIIINode;
using NodeList = base::XIIIList;
using Stream = base::XIIIStream;
using Texts = base::Array;                        // of base::Text
template <class T> T& variable(addr where) { return original::variable<T>(where); }

constexpr int32_t kPlayers = 4;                   // 0: nobody, 1: human, 2: the other hooligans
constexpr int32_t kPolice = 3;
constexpr float kNever = -3.4028235e38f;          // a score that nothing is worse than

template <class T> T* allocate(uint32_t bytes = sizeof(T)) { return guest::ptr<T>(base::allocate(bytes)); }
template <class T, class... A> T* create(A... args) {
    T* const o = allocate<T>();
    o->construct(args...);
    return o;
}
template <class T> void set(Ptr<T>& place, T* value) { place.value = guest::to_guest(value); }
template <class T> void destroy(Ptr<T>& place) { base::destroy_object(place.get()); place = {}; }
inline void begin(Object* o, addr table) { o->table = original::at(table); } // the object is an instance of the class with this table

// An array on the heap, of numbers or of pointers to objects that somebody else owns.
base::Array* create_array(addr compare = original::kCompareNumbers);
inline Numbers* create_numbers() { return static_cast<Numbers*>(create_array()); }
Numbers* copy_numbers(const Numbers*);
void delete_array(base::Array*);                  // null is allowed
template <class T> struct Pointers : base::Array {
    Ptr<T>* begin() const { return reinterpret_cast<Ptr<T>*>(data.get()); }
    T* operator[](int32_t i) const { return begin()[i].get(); }
    T* at(int32_t i) const { return i >= 0 && i < count ? (*this)[i] : nullptr; }
    void append(T* v) { if (resize(count + 1, 4)) set(begin()[count - 1], v); }
    void put(int32_t i, T* v) { if (i >= 0 && i < count) set(begin()[i], v); }
    void erase(int32_t i) { remove(i, 1, 4); }
    void clear() { reserve(0, 4); }
    // The original compares again with what moved into the place, without looking for the end: harmless, the place behind it is 0.
    void erase_all(const T* v) {
        for (int32_t i = 0; i < count; ++i) while ((*this)[i] == v) erase(i);
    }
};
template <class T> Pointers<T>& list_of(Objects<T>* o) { return static_cast<Pointers<T>&>(o->items); }
template <class T> Objects<T>* create_objects(bool owns) {
    return reinterpret_cast<Objects<T>*>(base::construct_objects(base::kProgram, allocate<base::XIIIObjects>(), owns));
}

template <class T> T* first_of(const NodeList* list) { return static_cast<T*>(list->first.get()); }
template <class T> T* next_of(const T* node) { return static_cast<T*>(node->next.get()); }

// ---- values as text, for the program's own commands and its editor ----------------------------------------
void add_text(Texts*, const char* text);
Numbers* numbers_from_text(const char* text);     // "1-3,7"; null without a text
char* text_from_numbers(const Numbers*);          // a new block
void add_numbers(Texts*, const Numbers*);
void add_property(Texts* names, Texts* values, const char* name, int32_t value);
void add_property(Texts* names, Texts* values, const char* name, const Numbers*); // null: a space
void set_numbers(Ptr<Numbers>&, const char* text);
Numbers* read_numbers(Stream*);                   // null when the stream has none
bool write_numbers(const Numbers*, Stream*);

// ---- x87 arithmetic where doubles alone would round differently ------------------------------------------
double times(long double exact, double factor);   // the exact product, rounded once
double arc_tangent_times(double x, double factor); // the x87 unit keeps 64 bits of an arc tangent until the next operation
// As the original compares: values that are no number count as 0. Elsewhere !(a > b) stands for the same reason instead of a <= b.
inline bool is_not_zero(double v) { return v < 0 || v > 0; }
constexpr double kOneByPi = 0.318309886183790671538, kTwoByPi = 0.636619772367581343076;
} // namespace hgn::opponents
