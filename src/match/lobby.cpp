#include "match/lobby.h"
#include "base/memory.h"
#include "core/log.h"
#include "match/program.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <format>

namespace hgn::match {
namespace {
using program::variables;
constexpr int32_t kNumbers[kPlaces] = {1, 2, 4, 5};   // of the players; 3 is the police
constexpr int32_t kHost = 1;

// ---- sending ----------------------------------------------------------------------------------------------
class Message {                                   // where the original functions can read it as well
public:
    explicit Message(const std::string& bytes) {
        text_->size = int32_t(bytes.size());
        text_->data = {base::allocate(uint32_t(bytes.size()))};
        std::memcpy(text_->data.get(), bytes.data(), bytes.size());
    }
    ~Message() { guest::free(text_->data.value); }
    Message(const Message&) = delete;
    void to_host() { send_to_host(&*text_); }
    void to_guests() { send_to_guests(&*text_); } // and to the host's own lobby
private:
    port::Temporary<Text> text_;
};
std::string badge_message(int message, int what, int32_t player, std::string_view content = std::string_view("\0", 1)) {
    std::string m = std::format("{} {} {}", message, what, player);
    m.resize(kBadgeContent);
    return m.append(content);
}

// ---- badges -----------------------------------------------------------------------------------------------
base::Image* new_image() { return base::construct_image(base::kProgram, guest::ptr<base::Image>(base::allocate(sizeof(base::Image)))); }
std::string_view head_of(const base::Image* i) { return {reinterpret_cast<const char*>(i), sizeof *i}; } // with pointers that mean nothing elsewhere
std::string_view next_block(int32_t player) {
    const Badges b = badges();
    const uint32_t n = b.next_block(player);
    return n ? std::string_view(reinterpret_cast<const char*>(b.picture(player)->pixels.get()) + b.done[size_t(player)], n) : std::string_view();
}
void set_badge(int32_t player, base::Image* i) { variables().badges[player] = {guest::to_guest(i)}; }
void drop_badge(int32_t player) {
    if (base::Image* const old = variables().badges[player].get()) old->delete_this();
    set_badge(player, nullptr);                   // the original keeps the address; see src/game/crash_guards.cpp
}
base::Image* own_badge() {
    const program::GraphicSource* const from = variables().menu->badge->picture.get();
    base::Image* const i = new_image();
    i->create(0, uint32_t(from->width), uint32_t(from->height), {.bits = 16, .first_row = 2, .red = 0xf800, .green = 0x7e0, .blue = 0x1f}, 0, false, 0);
    port::virtual_call<bool>(i, base::Image::kConvertGraphic, from->surface, addr{0});
    return i;
}
int32_t player_of(const char* text) { return text[4] - '0'; }
// An empty picture for the badge that the other side announces.
void expect_badge(const char* text) {
    const int32_t player = player_of(text);
    base::Image::Header h;
    std::memcpy(&h, text + kBadgeContent + sizeof(base::Object), sizeof h);
    drop_badge(player);
    base::Image* const i = new_image();
    set_badge(player, i);
    i->create(h.pitch, h.width, h.height, {h.bits, h.flags & base::Image::kOrigin, 0, h.red, h.green, h.blue, h.alpha}, h.flags & base::Image::kKind, false, h.version);
    variables().badge_bytes[player] = 0;
}
bool add_block(const char* text) {                // true: there is more
    const int32_t player = player_of(text);
    const uint32_t n = badges().next_block(player);
    if (n) std::memcpy(badges().picture(player)->pixels.get() + variables().badge_bytes[player], text + kBadgeContent, n);
    variables().badge_bytes[player] += n;
    return n == kBlock;
}
bool is_complete(int32_t player) { const base::Image* const i = badges().picture(player); return i && variables().badge_bytes[player] >= i->header.size; }
void use_badges() {                               // for the men of the teams
    const auto v = variables();
    for (int32_t player = 0; player < kBadges; ++player) {
        if (!is_complete(player)) continue;
        const addr picture = program::make_picture(v.menu->graphics, int32_t(kBadgeSide), int32_t(kBadgeSide));
        port::virtual_call<bool>(guest::ptr(picture), program::kTakeImage, badges().picture(player));
        program::set_team_picture(v.team_pictures, player, picture);
        drop_badge(player);
    }
}

// ---- texts ------------------------------------------------------------------------------------------------
struct Fields { int32_t first = -1, second = -1; std::string word; int count = 0; }; // what is missing keeps its value
Fields read(const char* text, bool two_numbers) {
    Fields f;
    char word[kTextRoom] = "";
    int32_t message;
    f.count = two_numbers ? std::sscanf(text, "%d %d %d %259s", &message, &f.first, &f.second, word) : std::sscanf(text, "%d %d %259s", &message, &f.first, word);
    f.word = word;
    return f;
}
void take_number(const char* text) {
    const auto v = variables();
    if (!v.multiplayer->guest || !*v.waits_for_number) return;
    const Fields f = read(text, true);            // only the first word of a name: fault of the original, a name with a space gets no number
    if (f.word != v.menu->player_name.get()) return;
    *v.waits_for_number = false;
    v.multiplayer->own_number = f.first;
    program::set_random(uint32_t(f.second));
    *v.unknown_flag = false;
}
void take_player_name(const char* text) {
    const auto v = variables();
    if (!v.multiplayer->guest) return;
    Fields f = read(text, false);
    if (f.first < 0 || f.first >= kPlaces) return;
    std::ranges::replace(f.word, '|', ' ');
    addr name = base::kProgram.at(0x5451a8);      // an empty text: nobody
    if (f.count == 3) {                           // the menu keeps a copy, and the original never frees it
        name = base::allocate(uint32_t(f.word.size() + 1));
        std::strcpy(guest::ptr<char>(name), f.word.c_str());
    }
    program::show_player(v.menu, kNumbers[f.first], name);
}
void take_game_settings(const char* text) {
    const auto v = variables();
    if (!v.multiplayer->guest) return;
    v.menu->kind_of_game = read(text, false).first;
    program::show_kind_of_game(v.menu, false);
    port::Temporary<std::array<Setting, 4>> settings;
    std::memcpy(&*settings, text + 11, sizeof *settings);
    program::take_settings(v.menu, &*settings);
}
void pause(bool on) {
    const auto v = variables();
    if (v.multiplayer->guest) {
        if (on && v.pause_window) program::show_pause(v.pause_window);
        else if (v.pause_window) program::hide_pause(v.pause_window);
    } else if (on) program::open_page(1, 2, 0x31, 8);
    else port::virtual_call<void>(v.engine, program::kContinue, v.session);
}
void set_level(const std::string& file) {
    program::Multiplayer& m = *variables().multiplayer;
    m.level_name[0] = 0;                          // every text without a level clears it, as in the original
    if (file.empty()) return;
    port::Temporary<std::array<char, kTextRoom>> path, part;
    const auto append = [&](const std::string& name) {
        std::memcpy(part->data(), name.c_str(), name.size() + 1);
        program::append_to_path(path->data(), part->data(), path->data());
    };
    program::folder_name(1, path->data());
    append("mplevel");
    append(file);
    std::memcpy(m.level_file, file.c_str(), file.size() + 1);
    std::memcpy(m.level_name, file.c_str(), file.size() + 1);
    std::strcpy(m.level_path, path->data());
    m.saved_path[0] = 0;
}
} // namespace

void receive_text(const Text* t) {
    const auto v = variables();
    const char* const text = t->data.get();
    std::string level;
    switch (t->size ? text[0] : 0) {
    case '1': take_number(text); break;
    case '2': {
        const Fields f = read(text, false);
        v.menu->kind_of_game = f.first;
        program::show_kind_of_game(v.menu, false);
        level = f.word;
        break;
    }
    case '3': take_player_name(text); break;
    case '4': take_game_settings(text); break;
    case '5': pause(text[2] == 'P'); break;
    case '6':
        if (v.multiplayer->hosting) collect_badge(text);
        else if (v.multiplayer->guest) send_own_badge(text);
        break;
    case '7':
        if (v.multiplayer->hosting) distribute_badges(text);
        else if (v.multiplayer->guest) take_badge(text);
        break;
    case '9':
        if (v.multiplayer->guest && read(text, false).first == v.multiplayer->own_number) v.menu->sent_away = true;
        break;
    default: break;
    }
    set_level(level);
}

// ---- badges, guest ------------------------------------------------------------------------------------------
void send_own_badge(const char* text) {
    const auto v = variables();
    const int32_t own = v.multiplayer->own_number;
    if (own < 0 || own >= kBadges) return;
    if (text[2] == '0') {
        program::next_stage(v.menu, 6);
        drop_badge(own);
        v.badge_bytes[own] = 0;
        set_badge(own, own_badge());
        Message(badge_message(6, 1, own, head_of(badges().picture(own)))).to_host();
    } else if (text[2] == '8') {
        const std::string_view block = next_block(own);
        Message(badge_message(6, 2, own, block)).to_host();
        v.badge_bytes[own] += kBlock;             // also behind the end
    }
}
void take_badge(const char* text) {
    const int32_t player = player_of(text);
    if (text[2] == '9') { use_badges(); return; }
    if (player < 0 || player >= kBadges) return;
    if (text[2] == '1') expect_badge(text);
    else if (text[2] != '2' || !add_block(text)) return;
    Message(badge_message(7, 8, player)).to_host();
}

// ---- badges, host -------------------------------------------------------------------------------------------
void collect_badge(const char* text) {
    const auto v = variables();
    program::BadgeCounters& n = *v.counters;
    const int32_t player = player_of(text), players = v.multiplayer->player_count();
    if (text[2] == '9') {                         // all guests are done: add the own one and announce everything
        drop_badge(kHost);
        set_badge(kHost, own_badge());
        v.badge_bytes[kHost] = badges().picture(kHost)->header.size;
        for (int32_t i = 0; i < kBadges; ++i) {
            if (!is_complete(i)) continue;
            v.badge_bytes[i] = 0;
            Message(badge_message(7, 1, i, head_of(badges().picture(i)))).to_guests();
            ++n.pictures;
        }
        return;
    }
    if (player < 0 || player >= kBadges) return;
    if (text[2] == '1') {
        expect_badge(text);
        if (++n.announced == players) Message(badge_message(6, 8, player)).to_guests();
    } else if (text[2] == '2') {
        const bool more = add_block(text);
        ++n.blocks;
        int32_t& count = more ? n.blocks : n.complete;
        if (!more) ++count;
        if (count != players) return;
        Message(badge_message(6, more ? 8 : 9, player)).to_guests();
        count = 1;
    }
}
void distribute_badges(const char* text) {
    const auto v = variables();
    program::BadgeCounters& n = *v.counters;
    if (text[2] == '9') {
        use_badges();
        program::next_stage(v.menu, 5);
        return;
    }
    if (text[2] != '8' || ++n.answers != (v.multiplayer->player_count() - 1) * n.pictures) return;
    // Everybody has everything so far. The original takes the size of one badge for all of them; here each has its own.
    bool last = true;
    for (int32_t i = 0; i < kBadges; ++i) {
        if (!badges().picture(i)) continue;
        const std::string_view block = next_block(i);
        Message(badge_message(7, 2, i, block)).to_guests();
        v.badge_bytes[i] += uint32_t(block.size());
        last &= block.size() < kBlock;
    }
    if (last) Message(badge_message(7, 9, 1)).to_guests();
    n.answers = 0;
}

// ---- search and end ----------------------------------------------------------------------------------------
void show_found_host(FoundHost* h) {
    const int32_t ping = std::max(h->ping, 0);
    h->ping = std::min(ping - ping / 4, 999);     // a quarter less than measured
    program::show_host(variables().menu, h);
}
void host_is_gone() {
    const LogOnUnwind failure("handling the loss of the host");
    const auto v = variables();
    const bool left = v.multiplayer->leaving;
    if (left) v.menu->end_of_match = 1;
    if (v.session) port::virtual_call<void>(v.session, program::kEndSession, 1);
    if (!left) v.menu->end_of_match = 2;
    v.multiplayer->leaving = false;
    if (!left) program::clear_hosts(v.menu);
}
} // namespace hgn::match
