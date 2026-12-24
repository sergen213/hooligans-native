#include "base/debug.h"
#include "base/object.h"

namespace hgn::base {
namespace {
constexpr auto kCdecl = port::Convention::Cdecl;
void write(port::addr function, const std::string& text) {
    const port::addr block = allocate(uint32_t(text.size()) + 1);
    if (!block) return;
    std::memcpy(guest::ptr(block), text.c_str(), text.size() + 1);
    port::Original<void(port::addr)>{"xiiigame", function, kCdecl}(block);
    guest::free(block);
}
} // namespace
bool debug_mode() { return port::Original<int()>{"xiiigame", 0x10002b80, kCdecl}() != 0; }
int debug_level() { return port::Original<int()>{"xiiigame", 0x10002c30, kCdecl}(); }
void write_debug_text(const std::string& text) { write(0x10002c50, text); }
void write_error_text(const std::string& text) { write(0x10002ec0, text); }
std::string name_of(Object* object) { return std::format("{:08X}:{}", guest::to_guest(object), object->class_name()); }
} // namespace hgn::base
