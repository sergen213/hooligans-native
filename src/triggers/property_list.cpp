#include "triggers/property_list.h"
#include <bit>
#include <charconv>
#include <cstdio>
#include <iterator>

namespace hgn::triggers {
PropertyList PropertyList::of_editor() {
    return {guest::ptr<base::Array>(original::at(original::kEditorNames)), guest::ptr<base::Array>(original::at(original::kEditorValues))};
}
void PropertyList::append(base::Array* list, const char* text) {
    base::Text t;
    t.construct();
    t.assign(text);
    if (list->resize(list->count + 1, sizeof t)) reinterpret_cast<base::Text*>(list->data.get())[list->count - 1].assign(t);
    t.clear();
}
void PropertyList::add_value(int32_t value) {
    char text[16];
    std::snprintf(text, sizeof text, "%d", value);
    append(values_, text);
}
void PropertyList::add(const char* name, int32_t value) { add_name(name); add_value(value); }
void PropertyList::add(const char* name, uint32_t value) {
    char text[16];
    std::snprintf(text, sizeof text, "%u", value);
    add(name, text);
}
void PropertyList::add(const char* name, float value) {
    char text[64];
    std::snprintf(text, sizeof text, "%.3f", double(value));
    add(name, text);
}
void PropertyList::add(const char* name, const Numbers& numbers, const char* each) {
    add(name, numbers.count);
    for (int32_t i = 0; i < numbers.count; ++i) {
        char text[32];
        std::snprintf(text, sizeof text, each, i);
        add(text, numbers[i]);
    }
}

int32_t to_number(const char* text) {
    if (!text) return 0;
    int32_t v = 0;
    const int found = std::sscanf(text, "%d", &v);
    // A fault of the original: for an empty text the result is the address of the text.
    return found > 0 ? v : found == 0 ? 0 : int32_t(guest::to_guest(text));
}
bool to_bool(const char* text) { return to_number(text) != 0; }
float to_float(const char* text) {
    if (!text) return 0;
    const char* p = text + std::strspn(text, " \t\n\v\f\r");
    if (!*p) return std::bit_cast<float>(guest::to_guest(text)); // the same fault
    if (*p == '+') ++p;
    const char* const digits = *p == '-' ? p + 1 : p;
    double v = 0;
    if ((*digits >= '0' && *digits <= '9') || *digits == '.') std::from_chars(p, p + std::strlen(p), v); // no "inf" as today's sscanf has it
    return float(v);
}
void replace_text(Ptr<char>& place, const char* text) {
    if (place) guest::free(place.value);
    const size_t bytes = std::strlen(text) + 1;
    place.value = base::allocate(uint32_t(bytes));
    std::memcpy(place.get(), text, bytes);
}

const char* name_of_param(int32_t param) {
    static constexpr const char* kNames[] = {"???", "money", "frags", "losses", "friendly fire", "building taken", "buildings lost", "beer drunk", "dope used", "whores fucked", "money spend",
        "units arrested", "owned pubs", "score", "victorious", "leaders total", "leaders alive", "unit count", "hardcore units", "Rats", "Ravers", "Bikers", "Bulches", "Chicks", "Suits",
        "Hoolies", "thing trashed", "cars trashed", "homes loot", "shops loot", "pubs loot", "weap loot", "dope loot", "sex loot", "score offfset", "burgles"};
    return uint32_t(param) < std::size(kNames) ? kNames[param] : "?"; // the original reads behind its table
}

Comparison to_comparison(const char* text) {
    switch (text ? *text : 0) {
    case '>': return Comparison::Greater;
    case '<': return Comparison::Less;
    case '!': return Comparison::Different;
    default: return Comparison::Equal;
    }
}
const char* sign_of(Comparison c) {
    switch (c) {
    case Comparison::Greater: return ">";
    case Comparison::Less: return "<";
    case Comparison::Equal: return "=";
    case Comparison::Different: return "!=";
    }
    return "?";
}
} // namespace hgn::triggers
