#include "match/checks.h"
#include "net/protocol.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <string>

namespace hgn::match {
namespace {
constexpr size_t kLongestName = kTextRoom - sizeof("***  DISCONNECTED");      // the longest text the program puts a name into
constexpr size_t kLongestLevel = kTextRoom - sizeof("C:\\Hooligans\\mplevel\\"); // it puts the folder before the file

class Words {                                     // reads like the program's sscanf with "%d %d %s"
public:
    explicit Words(std::string_view text) : rest_(text.substr(0, text.find('\0'))) {}
    std::optional<std::string_view> word() {
        rest_.remove_prefix(std::min(rest_.find_first_not_of(" \t\r\n\v\f"), rest_.size()));
        const std::string_view w = rest_.substr(0, rest_.find_first_of(" \t\r\n\v\f"));
        rest_.remove_prefix(w.size());
        return w.empty() ? std::nullopt : std::optional(w);
    }
    // A number from first to last; anything else is none.
    std::optional<int32_t> number(int32_t first, int32_t last) {
        const auto w = word();
        if (!w || w->size() > sizeof("-2147483648") - 1) return {};
        const std::string s(*w);
        char* end;
        const long v = std::strtol(s.c_str(), &end, 10);
        return *end || v < first || v > last ? std::nullopt : std::optional(int32_t(v));
    }
private:
    std::string_view rest_;
};

bool is_player(int32_t n) { return n == 1 || n == 2 || n == 4 || n == 5; } // 3 is the police

bool settings_fit(std::string_view text, const KindOfGame& kind) {
    constexpr size_t kAt = 11;                    // behind "4 0 92" and a gap
    Setting received[4];
    if (text.size() < kAt + sizeof received) return false;
    std::memcpy(received, text.data() + kAt, sizeof received);
    return std::ranges::equal(received, kind.settings, [](const Setting& a, const Setting& b) {
        return a.label == b.label && a.smallest == b.smallest && a.largest == b.largest && a.value >= a.smallest && (!a.largest || a.value <= a.largest);
    });
}
bool badge_fits(std::string_view text) {          // the original makes them in one format only (0x4065db)
    base::Image::Header h;
    if (text.size() < kBadgeContent + sizeof(base::Image)) return false;
    std::memcpy(&h, text.data() + kBadgeContent + sizeof(base::Object), sizeof h);
    return h.width && h.width <= kBadgeSide && h.height && h.height <= kBadgeSide && h.bits == 16 && h.pitch == h.width * 2 && h.red == 0xf800 && h.green == 0x7e0 && h.blue == 0x1f && !h.alpha;
}
bool badge_text(std::string_view text, Sender sender, const Badges& badges) { // "6 1 2": message, what to do, number of the player
    if (text.size() < 5 || text[1] != ' ' || text[3] != ' ') return false;
    const char message = text[0], what = text[2];
    const int32_t player = text[4] - '0';
    if (player < 0 || player >= kBadges) return false;
    const auto block_fits = [&] { return badges.picture(player) && text.size() >= kBadgeContent + badges.next_block(player); };
    if (sender == Sender::Guest) {
        if (message == '6' && what == '1') return badge_fits(text);
        if (message == '6' && what == '2') return block_fits();
        return message == '7' && what == '8' && badges.picture(player);
    }
    if (message == '6') return (what == '0' && is_player(badges.own)) || (what == '8' && badges.picture(badges.own)) || what == '9';
    return (what == '1' && badge_fits(text)) || (what == '2' && block_fits()) || what == '9';
}
} // namespace

uint32_t Badges::next_block(int32_t player) const {
    const base::Image* const p = picture(player);
    if (!p || !p->pixels) return 0;
    const uint32_t size = p->header.size, at = done[size_t(player)];
    return at < size ? std::min(kBlock, size - at) : 0;
}

bool acceptable_text(std::string_view text, Sender sender, std::span<const KindOfGame, kKindsOfGame> kinds, const Badges& badges) {
    if (text.empty()) return sender == Sender::Host; // the first one, when the host has not sent anything before
    if (text[0] == '6' || text[0] == '7') return badge_text(text, sender, badges);
    if (sender == Sender::Guest) return false;    // the guests of the original send nothing else
    Words w(text);
    w.word();
    switch (text[0]) {
    case '1': {                                   // your number, start of the random numbers of the display, your name
        const auto number = w.number(1, 5);
        const auto random = w.word(), name = w.word();
        return number && is_player(*number) && random && name && name->size() <= kLongestName && net::is_printable(*name);
    }
    case '2': {                                   // kind of game, file of the level
        const auto kind = w.number(0, kKindsOfGame - 1);
        const auto level = w.word();
        return kind && (!level || (level->size() <= kLongestLevel && level->find_first_of("\\/:") == std::string_view::npos && net::is_printable(*level)));
    }
    case '3': {                                   // place, name of the player there or nothing
        const auto place = w.number(0, kPlaces - 1);
        const auto name = w.word();
        return place && (!name || (name->size() <= kLongestName && net::is_printable(*name)));
    }
    case '4': {                                   // kind of game, bytes that follow
        constexpr int32_t kSize = sizeof(KindOfGame::settings);
        const auto kind = w.number(0, kKindsOfGame - 1);
        return kind && w.number(kSize, kSize) && settings_fit(text, kinds[size_t(*kind)]);
    }
    case '5': return text.size() > 2;             // pause and go on
    case '9': return w.number(1, 5).has_value();  // who has to go
    default: return false;
    }
}

bool acceptable_order(logic::OrderKind kind, std::string_view content) {
    if (kind == logic::OrderKind::Surrender) {    // the program looks for the name of the player (0x4059b0)
        int32_t player = 0;
        if (content.size() >= sizeof player) std::memcpy(&player, content.data(), sizeof player);
        return is_player(player);
    }
    if (kind != logic::OrderKind::Data) return true; // the simulation compares the size itself, and it looks things and players up
    return !content.empty() && content.size() <= size_t(kLongestOrder) && content.back() == 0 && (content[0] != 'S' || content.size() > 4) && net::is_printable(content); // 0x4036e0
}
} // namespace hgn::match
