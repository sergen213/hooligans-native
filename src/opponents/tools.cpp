#include "opponents/tools.h"
#include <cmath>
#include <cstdio>
#include <string>

namespace hgn::opponents {
base::Array* create_array(addr compare) {
    auto* const a = allocate<base::Array>();
    a->destroy = a->compare_key = 0;
    a->data = {};
    a->capacity = a->count = 0;
    a->compare = original::at(compare);
    a->step = 16;
    return a;
}
Numbers* copy_numbers(const Numbers* from) {
    Numbers* const to = create_numbers();
    to->set_count(from->count);
    for (int32_t i = 0; i < from->count; ++i) (*to)[i] = (*from)[i];
    return to;
}
void delete_array(base::Array* a) {
    if (!a) return;
    a->reserve(0, 4);
    guest::free(guest::to_guest(a));
}

void add_text(Texts* list, const char* text) {
    base::Text t;
    t.construct();
    t.assign(text);
    if (list->resize(list->count + 1, sizeof t)) reinterpret_cast<base::Text*>(list->data.get())[list->count - 1].assign(t);
    t.clear();
}
char* text_from_numbers(const Numbers* numbers) {
    constexpr int32_t kBytesForOne = 5;           // a fault of the original: too little for numbers with more than four digits
    char* const text = allocate<char>(uint32_t(numbers->count * kBytesForOne + 2));
    char* end = text;
    *end = 0;
    for (int32_t i = 0; i < numbers->count; ++i) {
        if (i) end += std::sprintf(end, ",");
        const int32_t first = (*numbers)[i];
        int32_t last = first;
        while (i + 1 < numbers->count && (*numbers)[i + 1] == last + 1) { ++last; ++i; }
        end += std::sprintf(end, "%d", first);
        if (last != first) end += std::sprintf(end, "-%d", last);
    }
    return text;
}
Numbers* numbers_from_text(const char* text) {
    create_numbers();                             // a fault of the original: made and forgotten
    if (!text) return nullptr;
    Numbers* const numbers = create_numbers();
    const auto skip = [&](auto matches) { while (matches(*text)) ++text; };
    const auto space = [](char c) { return c == ' '; };
    const auto digit = [](char c) { return c >= '0' && c <= '9'; };
    skip(space);
    int32_t first, last;
    while (*text && std::sscanf(text, "%d", &first) != 0) {
        skip(digit);
        if (*text == '-') {
            ++text;
            if (std::sscanf(text, "%d", &last) != 1) break;
            for (; first <= last; ++first) numbers->append(first);
            skip(digit);
        } else numbers->append(first);
        skip(space);
        if (*text != ',') break;
        ++text;
        skip(space);
    }
    return numbers;
}
void add_numbers(Texts* list, const Numbers* numbers) { add_text(list, text_from_numbers(numbers)); } // the original does not give the text back
void add_property(Texts* names, Texts* values, const char* name, int32_t value) {
    add_text(names, name);
    add_text(values, std::to_string(value).c_str());
}
void add_property(Texts* names, Texts* values, const char* name, const Numbers* numbers) {
    add_text(names, name);
    if (numbers) add_numbers(values, numbers);
    else add_text(values, " ");
}
void set_numbers(Ptr<Numbers>& place, const char* text) {
    delete_array(place.get());
    set(place, numbers_from_text(text));
}
Numbers* read_numbers(Stream* s) {
    const port::Temporary<int32_t> count;
    s->read_integer(&*count);
    if (*count == -1) return nullptr;
    Numbers* const numbers = create_numbers();
    numbers->set_count(*count);
    for (int32_t i = 0; i < *count; ++i) s->read_integer(&(*numbers)[i]);
    return numbers;
}
bool write_numbers(const Numbers* numbers, Stream* s) {
    if (!numbers) return s->write_integer(uint32_t(-1));
    s->write_integer(uint32_t(numbers->count));
    for (int32_t i = 0; i < numbers->count; ++i) s->write_integer(uint32_t((*numbers)[i]));
    return true;
}

double times(long double exact, double factor) {
    __extension__ using Wide = __float128;
    return double(Wide(exact) * Wide(factor));
}
double arc_tangent_times(double x, double factor) { return times(std::atan(static_cast<long double>(x)), factor); }
} // namespace hgn::opponents
