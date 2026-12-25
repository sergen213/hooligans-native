#pragma once
// What the messages of a match do in the menu. The host tells its guests number, level and settings. When he presses GO, the badges of the
// teams are exchanged:
//
//   host    6 0        send your badges                 guest   6 1 n    size and format of the badge of player n
//           6 8        the next block                           6 2 n    1024 bytes of it, the last time what is left
//           6 9        that was all; now the host sends all badges to everybody:
//           7 1 n      size and format                          7 8 n    got it
//           7 2 n      a block of each                          7 8 n    got it
//           7 9        the match begins
#include "match/session.h"

namespace hgn::match {
void receive_text(const Text*);                   // from the network, and the host's own ones
void send_own_badge(const char* text);            // "6 0" and "6 8", at a guest
void collect_badge(const char* text);             // "6 1", "6 2" and "6 9", at the host
void take_badge(const char* text);                // "7 1", "7 2" and "7 9", at a guest
void distribute_badges(const char* text);         // "7 8" and "7 9", at the host
void show_found_host(FoundHost*);
void host_is_gone();                              // the connection to the host has ended
} // namespace hgn::match
