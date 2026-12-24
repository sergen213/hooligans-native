#pragma once
// Read-only view of the running game for tests and the developer overlay. Verified for the USA files only; other
// files give an empty state (docs/simulation-analysis.md has the addresses).
#include <string>
#include <vector>

namespace hgn::game {
// Page of the menu, as Hooligans.exe 0x42c850 numbers them. The game keeps the last page while a mission runs.
enum class Page {
    None = 0, PublisherLogo = 1, DeveloperLogo = 2, IntroFilm = 3, IntroEnd = 4, Main = 5, MissionStart = 6, InGame = 7, Objectives = 8, Load = 9, Save = 10,
    Players = 11, Season = 12, Won = 13, Lost = 14, Riot = 15, Create = 16, CreateReady = 17, Hosting = 18, Browse = 19, BrowseReady = 20, Joined = 21,
    Disconnected = 22, AddAddress = 23, DisconnectedInGame = 24, Options = 25,
};
// Level files can start with any value; it counts when the mission ends.
enum class Outcome { Lost = 0, Won = 1, Open = 2, Neutral = 3 };
struct PlayerState { int id = 0, money = 0, units = 0, leaders = 0; Outcome outcome = Outcome::Open; };
struct GameState {
    bool known = false;             // the files are the verified ones and the game has built its menu
    Page page = Page::None;
    int mission = 0, unlocked = 0;  // 0 to 10
    bool in_mission = false;        // a mission is loaded
    bool running = false;           // and on the screen: false while a menu covers and stops it
    bool campaign = false, hosting = false, joined = false;
    bool waiting = false;           // for the orders of another computer
    int player = 0;                 // own number: 1, 2, 4 or 5; 3 is the police
    std::string level;              // "Level1"; empty in a match for two or more
    int frame = 0;                  // steps of the simulation; the level file sets the start, a save goes on where it was
    int ticks = 0;                  // steps since the program started
    int things = 0;                 // people, vehicles, buildings and scenery
    int compute_ms = 0, picture_ms = 0; // last step of the simulation; last whole tick
    unsigned random = 0;            // state of the simulation's random numbers; equal runs have equal values
    std::vector<PlayerState> players;
};
GameState read_state();             // any thread; values of one call may come from two neighbouring ticks
std::vector<std::string> describe(const GameState&); // lines for the overlay
const char* page_name(Page);
} // namespace hgn::game
