#include "logic/record.h"
#include "base/stream.h"
#include <cstring>

namespace hgn::logic {
void write_label(base::XIIIStream* s, std::string_view label) {
    const port::Temporary<base::Text> text;
    char plain[32] = {};
    label.copy(plain, sizeof plain - 1);
    text->assign(plain);
    s->write_text(*text);
    text->clear();
}
bool read_label(base::XIIIStream* s, std::string_view label, uint32_t longest) {
    constexpr uint32_t kLength = 4;               // bytes in front of a text
    struct Buffer { char text[256]; };
    const port::Temporary<Buffer> buffer;
    const int32_t start = s->tell();
    s->read_chars(buffer->text, longest);
    const bool found = std::memcmp(buffer->text + kLength, label.data(), label.size()) == 0;
    s->seek(start + (found ? int32_t(kLength + label.size()) : 0));
    return found;
}
} // namespace hgn::logic
