// The tests use the ports of the game and ask "everybody". So they run in a network of their own that has no way out.
#include "peer.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <gtest/gtest.h>
#include <net/if.h>
#include <sched.h>
#include <sys/ioctl.h>

namespace hgn::net::test {
bool g_private_network = false;
namespace {
bool enter_private_network() { // before the first thread
    if (unshare(CLONE_NEWUSER | CLONE_NEWNET) != 0) return false;
    const int fd = ::socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    ifreq r{};
    std::strcpy(r.ifr_name, "lo");
    bool up = ioctl(fd, SIOCGIFFLAGS, &r) == 0;
    r.ifr_flags |= IFF_UP;
    up = up && ioctl(fd, SIOCSIFFLAGS, &r) == 0;
    ::close(fd);
    return up;
}
} // namespace
} // namespace hgn::net::test

int main(int argc, char** argv) {
    testing::InitGoogleTest(&argc, argv);
    hgn::net::test::g_private_network = hgn::net::test::enter_private_network();
    const int result = RUN_ALL_TESTS();
    std::fflush(nullptr);
    std::_Exit(result);                           // the original has threads that never end, and they wait for objects exit() would destroy
}
