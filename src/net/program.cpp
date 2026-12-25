#include "net/program.h"
#include <arpa/inet.h>

namespace hgn::net {
namespace {
Program* g_program;                               // never destroyed: the network thread and the game's threads end with the process
}
void start_program(Loop::Hooks hooks) { g_program = new Program{Loop(std::move(hooks)), {}, {}, {}, {}}; }
Program& program() { return *g_program; }

uint32_t Program::open_network(int32_t kind, int32_t protocol, std::optional<std::string> address, int32_t port) {
    const auto network = std::make_shared<Network>(kind, protocol, address, port, nullptr);
    if (kind == kTcpIp) {
        std::optional<Address> one;
        if (address) one = Address{ntohl(inet_addr(address->c_str())), uint16_t(port)};
        if (!one || one->ip != kEverybody) network->search = std::make_unique<Search>(loop, one); // else not an address: nobody to ask
    }
    return networks.add(network);
}
} // namespace hgn::net
