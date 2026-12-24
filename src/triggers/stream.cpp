#include "triggers/stream.h"

namespace hgn::triggers {
bool find_name(Stream* s, const char* name, uint32_t looked_at) {
    constexpr int32_t kLength = 4;                // a text begins with its length
    const int32_t before = s->tell();
    const LocalText found;
    std::memset(found.get(), 0, 24);
    s->read_chars(found.get(), looked_at);
    const size_t n = std::strlen(name);
    const bool here = std::strncmp(found.get() + kLength, name, n) == 0;
    s->seek(here ? before + kLength + int32_t(n) : before);
    return here;
}
void write_name(Stream* s, const char* name) {
    base::Text text;
    text.construct();
    text.assign(name);
    s->write_text(text);
    text.clear();
}
bool read(Stream* s, Numbers& numbers) {
    const port::Temporary<int32_t> count;
    if (!s->read_integer(&*count)) return false;
    numbers.set_count(*count);
    for (int32_t i = 0; i < *count; ++i) if (!s->read_integer(&numbers[i])) return false;
    return true;
}
bool write(Stream* s, const Numbers& numbers) {
    if (!s->write_integer(uint32_t(numbers.count))) return false;
    for (int32_t i = 0; i < numbers.count; ++i) if (!s->write_integer(uint32_t(numbers[i]))) return false;
    return true;
}
} // namespace hgn::triggers
