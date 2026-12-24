#include "game/state.h"
#include "runtime/guest.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <format>
#include <iterator>
#include <sys/uio.h>
#include <unistd.h>

namespace hgn::game {
using guest::addr;
namespace {
// Hooligans.exe (base 0x400000)
constexpr addr kGame = 0x5450f0, kMenu = 0x545fb4, kLevel = 0x5460a8, kEngine = 0x545210, kWait = 0x5451f0, kTicks = 0x5451fc, kPictureMs = 0x546b1c;
// Logix.dll (preferred base 0x10000000)
constexpr addr kLogic = 0x100c4188, kComputeMs = 0x100c418c, kRandom = 0x100c42a0;

// The game frees its objects while another thread looks at them, so every read may fail.
template <class T> bool peek(addr at, T& to, size_t bytes = sizeof(T)) {
    iovec local{&to, bytes}, remote{reinterpret_cast<void*>(uintptr_t(at)), bytes};
    return at >= 0x10000 && process_vm_readv(::getpid(), &local, 1, &remote, 1, 0) == ssize_t(bytes);
}
template <class T = int> T get(addr at) { T v{}; return peek(at, v) ? v : T{}; }
addr object(addr variable) { return get<addr>(variable); }

struct Probe { addr at; std::array<uint8_t, 6> code; };
bool matches(const guest::Module& m, const Probe& p) {
    std::array<uint8_t, 6> found{};
    return peek(p.at - m.preferred + m.base, found) && found == p.code;
}
// Instructions that use the variables above; the DLL is relocated, so its probes avoid absolute operands.
bool verified(const guest::Module& exe, const guest::Module& logic) {
    return matches(exe, {0x402647, {0x8b, 0x0d, 0xb4, 0x5f, 0x54, 0x00}}) && matches(exe, {0x402670, {0x8b, 0x0d, 0xf0, 0x50, 0x54, 0x00}})
        && matches(exe, {0x402142, {0x8b, 0x0d, 0xa8, 0x60, 0x54, 0x00}}) && matches(exe, {0x403736, {0x8b, 0x0d, 0x10, 0x52, 0x54, 0x00}})
        && matches(exe, {0x42c863, {0x8b, 0x86, 0xee, 0x00, 0x00, 0x00}}) && matches(logic, {0x1005d9b5, {0x8b, 0x40, 0x19, 0xc3, 0x90, 0x90}})
        && matches(logic, {0x1005d995, {0x8b, 0x80, 0x99, 0x00, 0x00, 0x00}});
}
} // namespace

GameState read_state() {
    GameState s;
    static const guest::Module *exe = nullptr, *logic = nullptr;
    static int state = 0; // 0 not decided, 1 verified, -1 other files
    if (!state) {
        exe = guest::find_module("hooligans");
        logic = guest::find_module("logix");
        if (!exe || !logic) return s;
        state = verified(*exe, *logic) ? 1 : -1;
    }
    const addr menu = state > 0 ? object(kMenu) : 0, game = state > 0 ? object(kGame) : 0;
    if (!menu || !game) return s;
    s.known = true;
    s.page = Page(get(menu + 0xee));
    s.mission = get(menu + 0x10c);
    s.unlocked = get(menu + 0x110);
    s.campaign = get<uint8_t>(game + 0x558);
    s.hosting = get<uint8_t>(game + 0x559);
    s.joined = get<uint8_t>(game + 0x55a);
    s.player = get(game + 0x24);
    char level[32]{};
    if (peek(game + 0x24c, level)) { level[31] = 0; s.level = level; }
    s.ticks = get(kTicks);
    s.picture_ms = get(kPictureMs);

    const addr in_dll = logic->base - logic->preferred;
    const addr simulation = object(kLogic + in_dll), shown = object(kLevel);
    if (!simulation || !shown) return s;
    s.in_mission = true;
    s.running = object(object(kEngine) + 0x40) == shown;
    if (const addr wait = object(kWait); wait && s.running) s.waiting = get<uint8_t>(wait + 0x6a);
    s.frame = get(simulation + 0x19);
    s.things = get(simulation + 0x99);
    s.compute_ms = get(kComputeMs + in_dll);
    s.random = get<unsigned>(kRandom + in_dll);
    const addr list = object(simulation + 8), items = object(list + 0x14);
    const int count = std::min(get(list + 0x1c), 9);
    for (int id = 1; id < count; ++id) {
        const addr player = object(items + 4 * addr(id));
        const addr values = player ? object(object(player + 0x64) + 0xc) : 0; // GetPlayerParam, Logix.dll 0x1002dae0
        if (std::array<int, 19> v; values && peek(values, v)) s.players.push_back({id, v[1], v[18], v[16], Outcome(v[14])});
    }
    return s;
}

const char* page_name(Page p) {
    constexpr const char* names[] = {"none", "publisher logo", "developer logo", "intro film", "intro end", "main menu", "mission start", "in-game menu", "objectives", "load", "save", "players", "season",
        "won", "lost", "riot", "create game", "create game, map chosen", "hosting", "browse", "browse, server chosen", "joined", "disconnected", "add address", "disconnected in the game", "options"};
    const auto i = size_t(p);
    return i < std::size(names) ? names[i] : "unknown";
}

std::vector<std::string> describe(const GameState& s) {
    if (!s.known) return {"game state: unknown files or not started"};
    std::vector<std::string> out{std::format("page {} | mission {} of {} open | tick {} ({} ms)", page_name(s.page), s.mission + 1, s.unlocked + 1, s.ticks, s.picture_ms)};
    if (!s.in_mission) return out;
    out.push_back(std::format("{}{} | frame {} | {} things | random {} | simulation {} ms{}", s.level.empty() ? "match" : s.level, s.hosting ? " (host)" : s.joined ? " (guest)" : "", s.frame, s.things, s.random, s.compute_ms, s.waiting ? " | WAITING FOR ORDERS" : s.running ? "" : " | paused"));
    for (const auto& p : s.players)
        out.push_back(std::format("player {}{}: {} units, {} leaders, {} money{}", p.id, p.id == s.player ? " (you)" : p.id == 3 ? " (police)" : "", p.units, p.leaders, p.money, p.outcome == Outcome::Won ? ", won" : p.outcome == Outcome::Lost ? ", lost" : ""));
    return out;
}
} // namespace hgn::game
