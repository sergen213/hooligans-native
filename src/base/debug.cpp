#include "base/debug.h"
#include "base/object.h"
#include "base/platform.h"

namespace hgn::base {
namespace {
template <class Function> void write(Function function, const std::string& text) {
    const port::addr block = allocate(uint32_t(text.size()) + 1);
    if (!block) return;
    std::memcpy(guest::ptr(block), text.c_str(), text.size() + 1);
    function(block);
    guest::free(block);
}
} // namespace
bool debug_mode() { return platform::get_debug_mode() != 0; }
int debug_level() { return platform::get_debug_level(); }
void write_debug_text(const std::string& text) { write(platform::debug_message, text); }
void write_warning_text(const std::string& text) { write(platform::warning_message, text); }
void write_error_text(const std::string& text) { write(platform::error_message, text); }
std::string name_of(Object* object) { return std::format("{:08X}:{}", guest::to_guest(object), object->class_name()); }
} // namespace hgn::base
