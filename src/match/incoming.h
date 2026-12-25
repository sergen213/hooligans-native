#pragma once
// Reading what another computer sends.
#include "net/connection.h"

namespace hgn::match {
// Waits for all of the value. False: the connection or the game has ended.
template <class T> bool take(net::Connection& c, T& value) { return c.receive({reinterpret_cast<char*>(&value), sizeof value}); }
void complain(net::Connection&, const char* about); // once for each connection
} // namespace hgn::match
