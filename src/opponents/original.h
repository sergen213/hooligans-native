#pragma once
// Places in Hooligans.exe that the opponents use and that have no name elsewhere. Each entry goes away together with its original.
#include "base/library.h"

namespace hgn::opponents::original {
using port::addr;
inline addr at(addr where) { return base::kProgram.at(where); }

// call<bool(Thing*, int32_t)>(0x..., thing, 3) calls a method of the first argument, call_c a plain function
template <class Signature, class... A> auto call(addr where, A... args) { return port::Original<Signature>{"hooligans", where}(args...); }
template <class Signature, class... A> auto call_c(addr where, A... args) { return port::Original<Signature>{"hooligans", where, port::Convention::Cdecl}(args...); }
template <class T> T& variable(addr where) { return guest::ref<T>(at(where)); }

constexpr addr kMasterMind = 0x547be0;            // pointer to the opponents of the mission
constexpr addr kSectors = 0x547b30, kSectorsForPaths = 0x547b34; // pointer to the sectors that were made last, or whose map is used
constexpr addr kLastGas = 0x547cf8;               // time when the police threw tear gas
constexpr addr kCrewNumber = 0x547f30, kCrewsMade = 0x547f34, kCrewsEnded = 0x547f38;
constexpr addr kSituationsMade = 0x548368, kSituationsEnded = 0x54836c;
constexpr addr kTypedNumber = 0x547be4, kShownDetail = 0x548370; // what the player typed in the debug picture, and its mode
constexpr addr kPlayerColors = 0x547bf0, kBytesTaken = 0x548374, kBytesReturned = 0x548378; // for the debug picture
constexpr addr kTextWidth = 0x465b30, kPrintText = 0x465bb0; // methods of the engine's font
constexpr uint32_t kFontHeight = 0x428;             // place in the font
constexpr addr kNoAction = 0x40bc30;
constexpr addr kCompareNumbers = 0x42a720;        // functions for arrays
constexpr addr kCompareThings = 0x47c4c0, kCompareVehicles = 0x481880, kComparePointers = 0x4369a0, kAlwaysAfter = 0x479440, kCompareTexts = 0x47e750;
} // namespace hgn::opponents::original
