#pragma once
// Reading and writing of the values of an event. Later versions of the game put new values behind a name such as "PID:", and leave
// the value alone when a level or save does not have that name.
#include "base/stream.h"
#include "triggers/objects.h"

namespace hgn::triggers {
using Stream = base::XIIIStream;

// True and behind the name, or false and where it was.
bool find_name(Stream*, const char* name, uint32_t looked_at = 15);
void write_name(Stream*, const char* name);

bool read(Stream*, Numbers&);                     // the count, then the numbers
bool write(Stream*, const Numbers&);

// `value` lies in an object of the game. True even when the value itself is missing.
template <class T> bool read_named(Stream* s, const char* name, T& value, uint32_t looked_at = 15) {
    static_assert(sizeof(T) == 4);
    if (find_name(s, name, looked_at)) s->read_integer(&value);
    return true;
}
template <class T> bool write_named(Stream* s, const char* name, T value) {
    write_name(s, name);
    s->write_integer(uint32_t(value));
    return true;
}
} // namespace hgn::triggers
