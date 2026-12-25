#pragma once
// What the menu asks of the rest of the program: the game or match that runs, its rules and its level. Not rewritten yet.
#include "base/level.h"
#include "match/program.h"
#include "ui/calls.h"

namespace hgn::screens::session {
using port::addr;
using match::program::Multiplayer;
inline Multiplayer* game() { return guest::ref<port::Ptr<Multiplayer>>(base::kProgram.at(0x5450f0)).get(); }
inline port::Ptr<base::XIIILevel>& level() { return guest::ref<port::Ptr<base::XIIILevel>>(base::kProgram.at(0x5460a8)); } // the running mission
inline port::Ptr<base::XIIIObject>& rules() { return guest::ref<port::Ptr<base::XIIIObject>>(base::kProgram.at(0x5460ac)); } // what the simulation tells about it
inline addr& team_pictures() { return guest::ref<addr>(base::kProgram.at(0x5451f4)); }

template <class Signature> struct Call;           // of the running game
template <class R, class... A> struct Call<R(A...)> {
    addr at;
    R operator()(A... arguments) const { return port::Original<R(Multiplayer*, A...)>{"hooligans", at, port::Convention::Thiscall}(game(), arguments...); }
};
inline constexpr Call<void()> forget_players{0x4038f0}, begin{0x403970}, load_mission{0x403d30}, end{0x403f00}, quit{0x403fc0}, play_alone{0x404df0}, end_alone{0x404e40}, close{0x405000}, leave{0x4051a0}, run_match{0x405420},
    search{0x405710};
inline constexpr Call<void(int32_t, const char*, const char*)> save{0x404090}; // number of the level, name, file without extension
inline constexpr Call<void(const char*)> load{0x404820}, rename{0x405020}, browse{0x405060}, search_address{0x405820}, ask_address{0x405930};
inline constexpr Call<void(const char*, const char*)> host{0x404e50}; // what the others see, name of the player
inline constexpr Call<void(bool)> pause_for_all{0x4052a0};
inline constexpr Call<void(int32_t)> choose_team_pictures{0x405230};
inline constexpr Call<void(int32_t, const char*)> announce_name{0x405510};
inline constexpr Call<int32_t(int32_t)> take_place{0x4055c0}, free_place{0x405610}, number_of_place{0x405700}; // numbers of players: 1, 2, 4, 5
inline constexpr Call<void(match::FoundHost*)> join{0x405980};
inline constexpr Call<void(int32_t, int32_t, int32_t, int32_t)> open_page{0x404cd0};
inline constexpr port::Original<addr(addr)> construct_team_pictures{"hooligans", 0x401a80, port::Convention::Thiscall};
inline constexpr port::Original<void(addr)> clear_team_pictures{"hooligans", 0x4023e0, port::Convention::Thiscall};
inline constexpr port::Original<void(int32_t, int32_t, const base::Array*, const base::Array*)> set_up_match{"hooligans", 0x433e82, port::Convention::Cdecl}; // of the simulation: kind, players, settings, sizes of badges
inline constexpr port::Original<int32_t(int32_t, int32_t)> player_value{"hooligans", 0x433df2, port::Convention::Cdecl}; // number of the player, what
inline constexpr int32_t kHasWon = 14;            // player_value()
inline void ask_in_mission() { // the box with the question whether to go on
    port::Original<void(addr)>{"hooligans", 0x40d890, port::Convention::Thiscall}(guest::ref<addr>(base::kProgram.at(0x5451f0)));
}
inline void mark_restart() { guest::ref<bool>(guest::to_guest(game()) + 0x565) = true; }
template <size_t N> void keep(char (&to)[N], const char* text) { std::strcpy(to, text); }
void end_mission();                               // gives everything of the running mission or match back
} // namespace hgn::screens::session
