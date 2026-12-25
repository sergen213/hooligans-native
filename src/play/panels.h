#pragma once
// The panels over a mission, which are still original code, and the running game. They are missing while no mission runs.
#include "play/world.h"

namespace hgn::play::panels {
constexpr auto kThis = port::Convention::Thiscall;
struct Panel { addr table; };
template <class... A> using Call = port::Original<void(void*, A...)>;
inline Panel* minimap() { return variable<Panel>(0x545240).get(); }
inline Panel* shortcuts() { return variable<Panel>(0x5451cc).get(); }
inline Panel* extension() { return variable<Panel>(0x5451d4).get(); }
inline XIIIObject* info() { return variable<XIIIObject>(0x5451d8).get(); }
inline XIIIList* selected() { return variable<XIIIList>(0x5451e4).get(); } // nodes with the selected things
inline Panel* tutorial() { return variable<Panel>(0x5451e8).get(); }
inline Panel* wait_window() { return variable<Panel>(0x5451f0).get(); }
inline Thing* shown_thing() { return guest::ref<Ptr<Thing>>(guest::to_guest(info()) + 0xe9).get(); } // in the info panel

inline constexpr Call<int32_t, int32_t, uint32_t, logic::GroundMap*, uint32_t> add_to_minimap{"hooligans", 0x40ad10, kThis};
inline constexpr Call<int32_t, int32_t, uint32_t, logic::GroundMap*> remove_from_minimap{"hooligans", 0x40ab10, kThis};
inline constexpr Call<Thing*> add_shortcut{"hooligans", 0x40bc40, kThis};
inline constexpr Call<Thing*, bool> show_info{"hooligans", 0x4190f0, kThis};
inline constexpr Call<> refresh_info{"hooligans", 0x419410, kThis};
inline constexpr Call<int32_t> show_speech{"hooligans", 0x40cfa0, kThis}, show_points{"hooligans", 0x40cb30, kThis}, show_value{"hooligans", 0x40cc00, kThis}, set_goals{"hooligans", 0x40ccd0, kThis};
inline constexpr Call<> begin_mission{"hooligans", 0x40ccf0, kThis};
inline constexpr Call<const char*, int32_t> show_message{"hooligans", 0x40cae0, kThis}; // text, number of the player
inline constexpr Call<> pause{"hooligans", 0x40d810, kThis};
inline constexpr Call<Thing*> tutorial_arrived{"hooligans", 0x4334e0, kThis};
inline constexpr Call<Thing*, const logic::MoveStep*> tutorial_moved{"hooligans", 0x433550, kThis};
inline constexpr Call<Thing*, Thing*, bool> tutorial_entered{"hooligans", 0x433460, kThis}; // false: left
} // namespace hgn::play::panels
