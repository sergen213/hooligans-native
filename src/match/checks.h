#pragma once
// What another computer sends is looked at before the game uses it. The original believes everything: lengths, places in tables, sizes of
// pictures. All that the original program can send passes. The limits are the sizes of its own buffers and tables.
#include "base/image.h"
#include "logic/orders.h"
#include <span>
#include <string_view>

namespace hgn::match {
#pragma pack(push, 1)
struct Setting {                                  // one of the four of a kind of game
    uint32_t label;                               // address of a text in the program
    int32_t value, usual_value, smallest, largest; // largest 0: no limit
    uint8_t has_box, chosen, usually_chosen;      // has_box: can be switched off
};
struct KindOfGame { uint32_t number, texts[3]; Setting settings[4]; };
#pragma pack(pop)
static_assert(sizeof(Setting) == 0x17 && sizeof(KindOfGame) == 0x6c && offsetof(KindOfGame, settings) == 0x10);

constexpr int kKindsOfGame = 4, kPlaces = 4, kBadges = 8;
constexpr uint32_t kBlock = 1024;                 // bytes of a badge in one message
constexpr uint32_t kBadgeSide = 98;               // pixels
constexpr size_t kBadgeContent = 8;               // where its bytes start: "6 1 2", the end of the text and two bytes that mean nothing
constexpr int32_t kLongestText = kBadgeContent + kBlock;
constexpr size_t kTextRoom = 260;                 // of every text buffer in the program

struct Badges {                                   // the pictures of the teams, by the number of the player
    std::span<const port::Ptr<base::Image>, kBadges> pictures;
    std::span<const uint32_t, kBadges> done;      // bytes of each that have been sent or received
    int32_t own;                                  // number of the player at this computer

    base::Image* picture(int32_t player) const { return player >= 0 && player < kBadges ? pictures[size_t(player)].get() : nullptr; }
    uint32_t next_block(int32_t player) const;    // its size; 0 when nothing is left
};

enum class Sender : uint8_t { Host, Guest };
bool acceptable_text(std::string_view text, Sender, std::span<const KindOfGame, kKindsOfGame>, const Badges&);

// The longest order is a line of the chat, "S 2 [name] words": the program takes it apart in lines of 260 bytes.
constexpr int32_t kLongestOrder = 4 + kTextRoom - 2;
bool acceptable_order(logic::OrderKind, std::string_view content);
} // namespace hgn::match
