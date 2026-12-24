#pragma once
// The values of events as the level editor inside the game shows and changes them: as text.
#include "base/text.h"
#include "triggers/objects.h"

namespace hgn::triggers {
// Two lists of texts: names on the left, values on the right. Names begin with two spaces when they belong to a part of an event.
class PropertyList {
public:
    PropertyList(base::Array* names, base::Array* values) : names_(names), values_(values) {}
    static PropertyList of_editor();

    void add(const char* name, const char* value) { append(names_, name); append(values_, value); }
    void add(const char* name, int32_t value);
    void add(const char* name, uint32_t value);
    void add(const char* name, float value);
    void add(const char* name, bool value) { add(name, value ? "1: true" : "0: false"); }
    void add(const char* name, const Ptr<char>& value) { add(name, value ? value.get() : " "); }
    void add(const char* name, const Numbers&, const char* each); // the count, then every number under a name made from its place
    void add_name(const char* name) { append(names_, name); }
    void add_value(const char* value) { append(values_, value); }
    void add_value(int32_t value);
    base::Array* names() const { return names_; }
    base::Array* values() const { return values_; }
    static void append(base::Array*, const char*);
private:
    base::Array *names_, *values_;
};

int32_t to_number(const char* text);              // 0 when it is no number
bool to_bool(const char* text);
float to_float(const char* text);
void replace_text(Ptr<char>& place, const char* text);

const char* name_of_param(int32_t param);         // of a player

enum class Comparison : int32_t { Greater, Less, Equal, Different };
Comparison to_comparison(const char* text);       // by the first character; equal when it is none of the others
const char* sign_of(Comparison);
template <class T> bool holds(T a, Comparison how, T b) {
    switch (how) {
    case Comparison::Greater: return a > b;
    case Comparison::Less: return a < b;
    case Comparison::Equal: return a == b;
    case Comparison::Different: return a != b;
    }
    return false;
}
} // namespace hgn::triggers
