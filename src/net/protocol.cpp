#include "net/protocol.h"
#include <algorithm>
#include <cstdlib>
#include <utility>

namespace hgn::net {
namespace {
Packet packet(std::string_view rest) {
    const std::string text = "XIIIConnection|0.01|" + std::string(rest);
    Packet p{};
    std::copy_n(text.begin(), std::min(text.size(), p.size() - 1), p.begin());
    return p;
}
} // namespace

Packet search_packet() { return packet("0"); }
Packet answer_packet(std::string_view name, std::string_view info) { return packet(std::string(name) + '|' + std::string(info)); }
Packet join_packet(uint16_t port) { return packet("1|" + std::to_string(port)); }
Packet greeting_packet() { return packet("ServerToClientConnect"); }

std::vector<std::string> fields(std::span<const char> text, char separator) {
    std::vector<std::string> found;
    std::string field;
    const auto finish = [&] { if (!field.empty()) found.push_back(std::exchange(field, {})); };
    for (const char c : text) {
        if (!c) break;
        if (c == separator) finish();
        else field += c;
    }
    finish();
    return found;
}
std::optional<Answer> read_answer(std::span<const char> packet) {
    constexpr size_t kName = 31, kInfo = 14;
    constexpr long kKindsOfGame = 4;
    auto f = fields(packet);
    if (f.size() < 4) return {};
    auto line = fields(f[2], '~');
    if (line.size() < 4) return {};
    const long kind = std::strtol(line[2].c_str(), nullptr, 10);
    if (kind < 0 || kind >= kKindsOfGame) return {};
    line[0].resize(1);                             // one character each, and the kind is one digit now
    line[3].resize(1);
    line[1].resize(std::min(line[1].size(), kName - 6));
    f[3].resize(std::min(f[3].size(), kInfo));
    const Answer a{line[0] + '~' + line[1] + '~' + std::to_string(kind) + '~' + line[3], f[3]};
    return is_printable(line[0]) && is_printable(line[1]) && is_printable(line[3]) && is_printable(a.info) ? std::optional(a) : std::nullopt;
}
bool is_printable(std::string_view text) {
    for (size_t at = text.find('%'); at != text.npos; at = text.find('%', at + 1)) { // also the second of "%%": a line can begin with it
        const size_t end = text.find_first_not_of(" -+#0hlLwIFN", at + 1);           // flags and sizes
        if (end != text.npos && std::string_view("sSnZ*.123456789").contains(text[end])) return false;
    }
    return true;
}
std::optional<Request> read_request(std::span<const char> packet) {
    const auto f = fields(packet);
    if (f.size() < 3) return {};                   // the original crashes
    const long kind = std::strtol(f[2].c_str(), nullptr, 10); // text without a number counts as 0
    if (kind == Request::Search) return Request{Request::Search, 0};
    if (kind == Request::Join && f.size() > 3) return Request{Request::Join, uint16_t(std::strtol(f[3].c_str(), nullptr, 10))};
    return {};
}
} // namespace hgn::net
