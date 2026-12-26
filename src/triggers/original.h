#pragma once
// Places of what the events use in the part of the simulation (Logix.dll of 2002).
#include "port/port.h"

namespace hgn::triggers::original {
using port::addr;
inline constexpr const char* kModule = "logix";
inline addr at(addr where) { return port::place(kModule, where); }

// call<bool(Stream*, int32_t*)>(0x..., stream, &value) calls a method of the first argument, call_c a plain function
template <class Signature, class... A> auto call(addr where, A... args) { return port::Original<Signature>{kModule, where}(args...); }
template <class Signature, class... A> auto call_c(addr where, A... args) { return port::Original<Signature>{kModule, where, port::Convention::Cdecl}(args...); }

constexpr addr kTechLevel = 0x100b9e6c;           // tech level of the weapon shops
constexpr addr kEditorNames = 0x100c38e0, kEditorValues = 0x100c37e8; // the two lists that the level editor shows
constexpr addr kEditorListsClosed = 0x100c3628;   // bit 0: values, bit 1: names
constexpr addr kClearText = 0x1005e8e0, kCompareTexts = 0x1005e940; // functions for the elements of such a list
constexpr addr kAtExit = 0x1006a340;               // C library; only beside the original (src/compare)
} // namespace hgn::triggers::original
