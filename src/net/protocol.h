#pragma once
// What travels outside a running game. Every packet has 256 bytes and holds a text whose fields are separated by '|':
//
//   XIIIConnection|0.01|0                    who has a game?                      by UDP to the host
//   XIIIConnection|0.01|name|info            here is one                          the host's answer
//   XIIIConnection|0.01|1|port               connect to me at this TCP port       by UDP to the host
//   XIIIConnection|0.01|ServerToClientConnect                                     first bytes of the TCP connection
//
// Behind the text the original sends what lay on its stack. Nobody reads that, and here it is zero. Neither side looks at the name of
// the protocol or its version.
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace hgn::net {
constexpr uint16_t kFirstPort = 13013, kLastPort = 13031; // UDP ports of a host

using Packet = std::array<char, 256>;
Packet search_packet();
Packet answer_packet(std::string_view name, std::string_view info); // cut when too long; the original writes past the end
Packet join_packet(uint16_t port);
Packet greeting_packet();

// Empty fields do not count, as with strtok.
std::vector<std::string> fields(std::span<const char> text, char separator = '|');

// A host's answer. For the game the name is a line "number of the level~its name~kind of game~players" and the information the name of the
// player. The program copies both into 32 and 14 bytes (0x4724a0) and uses the kind as an index (0x4223b0), all without looking: a line it
// cannot show gives nothing here, and what is too long is cut, in the line the name of the level. A player's name of 14 letters is allowed: the
// program writes the address behind it, over its end.
struct Answer { std::string name, info; };
std::optional<Answer> read_answer(std::span<const char> packet);

// The program prints lines of the chat, names and lists as formats of printf (0x40c46e). "100%" is harmless and "50% off" shows a strange
// number, but "%s" reads any address. False: such a text, also one with a width, which can make a line of any length.
bool is_printable(std::string_view text);

struct Request { enum Kind { Search = 0, Join = 1 } kind; uint16_t port; };
std::optional<Request> read_request(std::span<const char> packet); // nothing: not for a host
} // namespace hgn::net
