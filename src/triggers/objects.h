#pragma once
// Tools for the objects that events own.
#include "base/debug.h"
#include "base/rtti.h"
#include "logic/classes.h"
#include "triggers/original.h"

namespace hgn::triggers {
using logic::Numbers;
using Object = base::XIIIObject;
using port::addr;
using port::Ptr;
using ObjectList = logic::Objects<Object>;

namespace slot {                                  // places in the tables of all conditions and actions, 28 to 30 of events as well
constexpr uint32_t ListProperties = 27, SetProperty = 28, Describe = 29, Execute = 30, Title = 31;
}

// A new object is an instance of the class to which this table belongs.
inline void begin(Object* o, addr table) { o->table = original::at(table); o->references = {}; }
inline void end_base(Object* o) { original::call<void(Object*)>(0x1005f2d0, o); } // after the destructor of the class itself
template <class T, class... A> T* create(A... args) {
    T* const o = logic::allocate<T>();
    o->construct(args...);
    return o;
}
ObjectList* create_list();                        // of objects that it owns

// Room for a text that original functions read or write, for the time of one call.
class LocalText {
public:
    LocalText() : bytes_(272), at_(port::push_stack(bytes_)) { *get() = 0; }
    explicit LocalText(const char* text) : bytes_((uint32_t(std::strlen(text)) + 16) & ~15u), at_(port::push_stack(bytes_)) { std::strcpy(get(), text); }
    ~LocalText() { port::pop_stack(bytes_); }
    LocalText(const LocalText&) = delete;
    LocalText& operator=(const LocalText&) = delete;
    char* get() const { return guest::ptr<char>(at_); }
private:
    uint32_t bytes_;
    addr at_;
};
// Numbers of the same kind, empty at first.
class LocalNumbers {
public:
    LocalNumbers() { logic::initialize(*numbers_); }
    ~LocalNumbers() { numbers_->clear(); }
    LocalNumbers(const LocalNumbers&) = delete;
    LocalNumbers& operator=(const LocalNumbers&) = delete;
    Numbers* operator->() const { return &*numbers_; }
    Numbers& operator*() const { return *numbers_; }
private:
    port::Temporary<Numbers> numbers_;
};
} // namespace hgn::triggers
