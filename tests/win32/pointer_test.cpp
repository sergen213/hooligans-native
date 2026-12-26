// The game's type checks ask IsBadReadPtr for every object. It is answered by 32-bit code of our own.
#include "runtime/guest.h"
#include "compare/machine.h"
#include "runtime/sync.h"
#include "compare/win32/host.h"
#include <array>
#include <gtest/gtest.h>
#include <vector>

using namespace hgn;
namespace {
struct Quiet final : win32::Host {
    void present(const win32::Frame&) override {}
    void set_cursor(uint32_t) override {}
    void warp_mouse(int, int) override {}
    int message_box(std::string_view, std::string_view, uint32_t) override { return 1; }
} g_host;
constexpr uint32_t kPointers[] = {0, 1, 0xffff, 0x10000, 0x10001, 0x400000, 0x7ffeffff, 0x7fff0000, 0x7fff0001, 0x80000000, 0xffffffff};
std::vector<uint32_t> g_read, g_write;
void ask(guest::Call&) {
    for (const uint32_t p : kPointers) {
        g_read.push_back(guest::call(guest::find_export("kernel32", "IsBadReadPtr"), {p, 4}));
        g_write.push_back(guest::call(guest::find_export("kernel32", "IsBadWritePtr"), {p, 4}));
    }
}
} // namespace

TEST(Pointers, OnlyTheAddressSpaceOfAProgramIsGood) {
    win32::install({}, g_host);
    guest::use_machine_code(); guest::install_signal_handlers();
    const uint32_t thread = guest::create_thread(guest::make_thunk("ask", &ask, 4), 0, 0, false, nullptr);
    ASSERT_EQ(guest::wait_objects(std::array{thread}, false, 5000), 0u);
    guest::handles().close(thread);
    ASSERT_EQ(g_read.size(), std::size(kPointers));
    for (size_t i = 0; i < std::size(kPointers); ++i) {
        const uint32_t bad = kPointers[i] < 0x10000 || kPointers[i] >= 0x7fff0000;
        EXPECT_EQ(g_read[i], bad) << std::hex << kPointers[i];
        EXPECT_EQ(g_write[i], bad) << std::hex << kPointers[i];
    }
}
