// Where the functions and variables of network matches sit in the program.
#include "match/bindings.h"
#include "match/lobby.h"
#include "match/program.h"

namespace hgn::match {
namespace {
using enum port::Convention;
addr place(addr at) { return port::place("hooligans", at); }

// Member functions have the object as their first parameter.
template <auto Fn> struct Method;
template <class T, class R, class... A, R (T::*Fn)(A...)> struct Method<Fn> { static R call(T* self, A... a) { return (self->*Fn)(a...); } };
template <class T, class R, class... A, R (T::*Fn)(A...) const> struct Method<Fn> { static R call(T* self, A... a) { return (self->*Fn)(a...); } };

// The constructors of the original know their virtual table, and the last step is a variable of its own for the host and for the guest.
Exchange* init_base(Exchange* x) { x->init(place(0x4fbcec)); return x; }
LocalExchange* init_local(LocalExchange* x) { return x->init(tables().local); }
HostExchange* init_host(HostExchange* x, uint32_t server, int32_t delay) { return x->init(tables().host, server, delay); }
GuestExchange* init_guest(GuestExchange* x, uint32_t connection) { return x->init(tables().guest, connection); }
void begin(Exchange* x, const Callbacks* c) { x->begin(*c); }
bool host_step(HostExchange* x, int32_t number) { return x->step(number, guest::ref<int32_t>(place(0x53cc1c))); }
bool guest_step(GuestExchange* x, int32_t number) { return x->step(number, guest::ref<int32_t>(place(0x53d1b8))); }
bool add_player(HostExchange* x, const Player* p) { return x->add_player(*p); }
void remove_player(HostExchange* x, const Player* p) { x->remove_player(*p); }
Steps* init_steps(Steps* s) { *s = {}; return s; }

constexpr port::Binding kTable[] = {
    port::bind<&receive_text, Cdecl>("hooligans", 0x405e00, "match::receive_text"),
    port::bind<&show_found_host, Cdecl>("hooligans", 0x406320, "match::show_found_host"),
    port::bind<&host_is_gone, Cdecl>("hooligans", 0x4063d0, "match::host_is_gone").with_unwind(0x406490),
    port::bind<&send_own_badge, Cdecl>("hooligans", 0x4064c0, "match::send_own_badge"),
    port::bind<&take_badge, Cdecl>("hooligans", 0x4066a0, "match::take_badge"),
    port::bind<&collect_badge, Cdecl>("hooligans", 0x406910, "match::collect_badge"),
    port::bind<&distribute_badges, Cdecl>("hooligans", 0x406d60, "match::distribute_badges"),
    port::bind<&start_game, Cdecl>("hooligans", 0x471ca0, "match::start_game"),
    port::bind<&end_exchange, Cdecl>("hooligans", 0x471d10, "match::end_exchange"),
    port::bind<&make_host_exchange, Cdecl>("hooligans", 0x471d30, "match::make_host_exchange"),
    port::bind<&make_guest_exchange, Cdecl>("hooligans", 0x471da0, "match::make_guest_exchange"),
    port::bind<&give_order, Cdecl>("hooligans", 0x471e10, "match::give_order"),
    port::bind<&run_step, Cdecl>("hooligans", 0x471e30, "match::run_step"),
    port::bind<&open_match, Cdecl>("hooligans", 0x471e80, "match::open_match"),
    port::bind<&close_match, Cdecl>("hooligans", 0x471f30, "match::close_match"),
    port::bind<&send_guest_away, Cdecl>("hooligans", 0x471f50, "match::send_guest_away"),
    port::bind<&rename_match, Cdecl>("hooligans", 0x471f70, "match::rename_match"),
    port::bind<&send_to_guests, Cdecl>("hooligans", 0x471f90, "match::send_to_guests"),
    port::bind<&greet, Cdecl>("hooligans", 0x472070, "match::greet"),
    port::bind<&receive_from_guest, Cdecl>("hooligans", 0x4720e0, "match::receive_from_guest"),
    port::bind<&prepare_guest, Cdecl>("hooligans", 0x472340, "match::prepare_guest"),
    port::bind<&leave_match, Cdecl>("hooligans", 0x4723c0, "match::leave_match"),
    port::bind<&hang_up, Cdecl>("hooligans", 0x472410, "match::hang_up"),
    port::bind<&search_address, Cdecl>("hooligans", 0x472440, "match::search_address"),
    port::bind<&search_network, Cdecl>("hooligans", 0x472470, "match::search_network"),
    port::bind<&show_hosts, Cdecl>("hooligans", 0x4724a0, "match::show_hosts"),
    port::bind<&join_match, Cdecl>("hooligans", 0x472590, "match::join_match"),
    port::bind<&send_to_host, Cdecl>("hooligans", 0x472630, "match::send_to_host"),
    port::bind<&lost_host, Cdecl>("hooligans", 0x4726a0, "match::lost_host"),
    port::bind<&receive_from_host, Cdecl>("hooligans", 0x4726b0, "match::receive_from_host"),
    port::bind<&release_host_start_game_buffer, Cdecl>("hooligans", 0x472970, "match::release_host_start_game_buffer"),
    port::bind<&init_local>("hooligans", 0x472990, "LocalExchange::init"),
    port::bind<&begin>("hooligans", 0x4729b0, "LocalExchange::start"),
    port::bind<&Method<&LocalExchange::add>::call>("hooligans", 0x4729c0, "LocalExchange::add"),
    port::bind<&Method<&LocalExchange::step>::call>("hooligans", 0x472a00, "LocalExchange::step"),
    port::bind<&init_host>("hooligans", 0x472a90, "HostExchange::init"),
    port::bind<&Method<&HostExchange::start>::call>("hooligans", 0x472b00, "HostExchange::start"),
    port::bind<&add_player>("hooligans", 0x472ba0, "HostExchange::add_player"),
    port::bind<&remove_player>("hooligans", 0x472c00, "HostExchange::remove_player"),
    port::bind<&Method<&HostExchange::add>::call>("hooligans", 0x472cc0, "HostExchange::add"),
    port::bind<&host_step>("hooligans", 0x472d30, "HostExchange::step"),
    port::bind<&Method<&HostExchange::send_own>::call>("hooligans", 0x472da0, "HostExchange::send_own"),
    port::bind<&Method<&HostExchange::carry_out_due>::call>("hooligans", 0x472ea0, "HostExchange::carry_out_due"),
    port::bind<&Method<&HostExchange::receive>::call>("hooligans", 0x472ff0, "HostExchange::receive"),
    port::bind<&Method<&HostExchange::send_complete>::call>("hooligans", 0x4731e0, "HostExchange::send_complete"),
    port::bind<&init_guest>("hooligans", 0x4733e0, "GuestExchange::init"),
    port::bind<&Method<&GuestExchange::start>::call>("hooligans", 0x473430, "GuestExchange::start"),
    port::bind<&Method<&GuestExchange::add>::call>("hooligans", 0x473490, "GuestExchange::add"),
    port::bind<&guest_step>("hooligans", 0x473520, "GuestExchange::step"),
    port::bind<&Method<&GuestExchange::send_own>::call>("hooligans", 0x473590, "GuestExchange::send_own"),
    port::bind<&Method<&GuestExchange::carry_out_due>::call>("hooligans", 0x4737f0, "GuestExchange::carry_out_due"),
    port::bind<&Method<&GuestExchange::receive>::call>("hooligans", 0x473930, "GuestExchange::receive"),
    port::bind<&Method<&GuestExchange::set_delay>::call>("hooligans", 0x473b10, "GuestExchange::set_delay"),
    port::bind<&init_base>("hooligans", 0x473b40, "Exchange::init"),
    port::bind<&begin>("hooligans", 0x473b60, "Exchange::begin"),
    port::bind<&init_steps>("hooligans", 0x473bb0, "Steps::init"),
    port::bind<&Method<&Steps::select>::call>("hooligans", 0x473bc0, "Steps::select"),
    port::bind<&Method<&Steps::add>::call>("hooligans", 0x473be0, "Steps::add"),
    port::bind<&Method<&Steps::player_done>::call>("hooligans", 0x473c30, "Steps::player_done"),
    port::bind<&Method<&Steps::complete>::call>("hooligans", 0x473c40, "Steps::complete"),
    port::bind<&Method<&Steps::drop_first>::call>("hooligans", 0x473c60, "Steps::drop_first"),
    port::bind<&Method<&Steps::find_or_add>::call>("hooligans", 0x473c80, "Steps::find_or_add"),
};
} // namespace

std::span<const port::Binding> bindings() { return kTable; }

Session& session() { return guest::ref<Session>(place(0x547270)); }
Tables tables() { return {place(0x4fbc74), place(0x4fbc9c), place(0x4fbcc4)}; }
Handlers original_guest_handlers() { return {place(0x4726a0), place(0x4726b0)}; }
program::Variables program::variables() {
    const auto object = [](addr at) { return guest::ptr(guest::ref<addr>(place(at))); };
    return {static_cast<Multiplayer*>(object(0x5450f0)), static_cast<Menu*>(object(0x545fb4)), object(0x5460a8), object(0x545210), object(0x5451f0), object(0x5451f4),
            guest::ptr<Ptr<base::Image>>(place(0x5450d0)), guest::ptr<uint32_t>(place(0x545148)), guest::ptr<BadgeCounters>(place(0x545190)),
            guest::ptr<bool>(place(0x529050)), guest::ptr<bool>(place(0x545188))};
}
std::span<const KindOfGame, kKindsOfGame> kinds_of_game() { return std::span<const KindOfGame, kKindsOfGame>(guest::ptr<KindOfGame>(place(0x52eda8)), kKindsOfGame); }
Badges badges() {
    const auto v = program::variables();
    return {std::span<const Ptr<base::Image>, kBadges>(v.badges, kBadges), std::span<const uint32_t, kBadges>(v.badge_bytes, kBadges), v.multiplayer ? v.multiplayer->own_number : 0};
}
} // namespace hgn::match
