# Multiplayer

Reference: USA files, `XIIIConnection.dll` (base 0x10000000), `Hooligans.exe`. "Live" = two native programs in a private
network namespace of one computer. Nothing was sent to a real network.

## 1. What the game offers

| Item | Value |
|---|---|
| Players | up to 4; numbers 1, 2, 4, 5 (table 0x529058), number 3 is the police. The host may start alone |
| Maps | 7 (`mplevel1` to `mplevel7`) |
| Modes | Last Man (0), The Cup (1), Drink It (2), Strategic (6): table 0x52eda8 |
| Settings | leaders 1 to 8, start money 0 to 50,000; optional time limit 1 to 360 minutes and score 10 to 9,999, depending on the mode. Start values: 3 leaders, 1000, 20 minutes (The Cup: 10), 1000 (The Cup: 500, Drink It: 5000) |
| Finding a host | search in the local network, or an address typed by hand (kept in the player's profile) |
| Lobby | list of players, host can remove one, host presses GO. There is no "ready" button and no password. The code has a chat (0x40c070); the hosts and guests of our tests did not use it. Team badges are exchanged before the start |
| Pause, save | none found. Escape in a match offers only to leave. The program has messages for pause and go on (0x405e00) and code to continue a saved match (0x42bcc0), but we found no place that sends the pause or opens the save page |
| Internet service, DirectPlay | none. Winsock 1.1 only |

## 2. Network use

| Step | What happens |
|---|---|
| Host starts | UDP socket on the first free port from **13013 to 13031** (0x10002280), one thread that answers |
| Search | datagram of 256 bytes, `XIIIConnection\|0.01\|0`, to 255.255.255.255 on all 19 ports (0x10001d10). A typed address is asked on port 13013 only (0x10001bf0). The answer has the name and a line with level, mode and number of players. A thread collects answers and tries again every 200 ms; the ping comes from the system clock |
| Join | the **guest** opens a TCP socket on a random port, listens, and sends `XIIIConnection\|0.01\|1\|port` to the host by UDP (0x10001510). **The host connects back** (0x10002840) and sends 256 bytes of greeting |
| Then | one TCP connection per guest. The guests talk to the host only, the host sends to all (`MultiCast`) |

Consequences: a guest needs a firewall rule for incoming TCP connections from the host; address translation between the two
does not work without a tunnel. The host needs UDP 13013 to 13031.

The guest's main thread stands still in `accept` until the host answers. If the datagram is lost it waits for ever
(original behaviour).

Notifications are window messages 0x400 to 0x43f, one number per connection: the DLL finds the game's window by its title and
puts its own procedure in front (0x10001200, 0x10001020). It asks for `FD_READ` and `FD_CLOSE`, switches reading off while it
handles a message and on again afterwards.

Weak points of the DLL:

* `Read` (0x100014b0) reports success for any result except an error, also when fewer bytes came. One short read shifts all later
  messages.
* A close with an error number is only logged, the connection is not removed (0x10001020). After a crash of one computer
  the others can wait for ever.
* The EXE keeps the addresses of the badges after it has deleted them (0x406743, 0x406de8). A second `7 1` or `6 1` on the same
  connection deletes one again (0x40683b), a second `7 2` writes into freed memory. The normal order of messages never does this, because
  every new exchange clears the addresses first (0x405455). The port clears them at once.
* While a message is incomplete the EXE reads in a loop without a pause (0x472130 and similar places).

## 3. Messages on the TCP connection

First byte = kind (`Hooligans.exe` 0x4720e0 for the host, 0x4726b0 for a guest):

| Kind | Content |
|---|---|
| 0 / 1 | player joins / leaves: 37 bytes with name, address, port |
| 3 | length (4), text command, see below |
| 4 | delay of orders in steps (4); the exchange starts |
| 5 | step (4), number of orders (4), per order: kind (2), length (4), data |

Text commands (0x405e00): `1` your number, start value of the display's random numbers, name; `2` map; `3` name of a
player; `4` settings of the match (one table row of 108 bytes); `5 P`/`5 R` pause and go on; `6`, `7` badges in pieces of
1024 bytes and the start signal; `9` you were removed.

## 4. Lockstep

* Every computer runs the whole simulation. Only orders travel (0x472990 to 0x473c80).
* In each step a guest sends its orders of step *n*, or an empty one. The host collects all players, sends the sum to everybody.
  Each computer carries it out at step *n + delay*.
* The delay belongs to the host's options: 12, 6 or 2 steps (0x429900), that is 1000, 500 or 167 ms.
* If the orders for a step are missing, the step is not run (0x407d50, answer of 0x4737f0). After 25 tries (2 s) a window
  "waiting" appears. There is **no time limit**. (0x4333f0 in the same function is the tutorial, not the network.)
* The random numbers of the simulation start with 666 on all computers (`Logix.dll` 0x1005a400).
* There is no comparison of the states: a difference between two computers stays unnoticed.
* A player who leaves through Escape says goodbye with message 1; the host turns it into a surrender order (kind 0x39), the
  others see a message and play on. If the host leaves or disappears, the guests go back to the menu.
* **A guest that disappears without a goodbye stops the match for ever**: crash, lost connection, but also closing the
  window. The host's handler for closed connections is an empty function (0x40bc30, set at 0x471e80), so the player is never
  removed. All others see "waiting for other players" and can only leave. This is the original's behaviour, not the port's.

The match runs as fast as the slowest computer, at most 12 steps per second.

## 5. Our code (`src/net`, `src/match`)

`XIIIConnection.dll` is rewritten completely and no longer loaded; the game runs without the file. Only `HGN_PORT=original` still takes it,
together with the old Winsock layer (`src/compare/win32/winsock.cpp`). Texts, lengths, ports and order of everything on the network are those of the
original, so both can play together. The program gets the same 26 functions from `src/net/bindings.cpp`.

What differs on purpose:

| Original | Here |
|---|---|
| `Read` takes a part of a message for the whole one (section 2) | waits for the rest and keeps what has come |
| An end with an error number is only logged | is an end like any other, so guests notice a crashed host |
| A thread for each search, which the program never ends; one more for the host | one thread waits for everything |
| A connection to a guest holds up all other questions to the host | they are answered meanwhile |
| Behind the text of a UDP packet: what lay on the stack | zeros |
| A request with missing fields, a name longer than a packet: crash | ignored, cut |
| The search finds nobody without a default route | also asks each network by its own broadcast address |

What stays: a guest waits without a time limit when its question is lost, neither side checks name or version of the protocol, and the ping counts
in steps of 200 ms and is about minus one minute when a full minute passes between question and answer.

### Messages of other players

`src/match` replaces the functions that exchange orders, settings and the list of players (0x405e00 to 0x406d60, 0x471ca0 to 0x473c80). The original
uses numbers and lengths out of a message without looking at them. Ours leaves out messages that no original game sends: unknown players,
men that the sender does not own, places outside the map, texts without an end, wrong lengths, messages at the wrong time.

### Proposal for the Enhanced profile

When the connection of a guest closes without a goodbye, the host program could do what the goodbye does: find the player whose
record (game object + 0x28 + 4 · *i*, connection at + 0x21) belongs to it, call 0x405c80 with the record, 0x472c00 on the
exchange object [0x547270], and send message 1 to the others. The place is the close handler in the table at 0x5472e8.
Nothing of this is written; the Classic profile must keep the original's behaviour.

## 6. Results

Scripts: `tests/saves/scripts/lan-*.txt`; `scripts/tests/lan_check.sh` runs them.

| Check | Result |
|---|---|
| Search, join, player list on both sides | PASS live |
| Start of a match for two, map 2, Last Man | PASS live |
| Same simulation on both computers, with orders from both | PASS live: at all 45 steps seen on both sides (up to step 658) random state, money, men and number of things were equal |
| Host leaves in the match | PASS live: the guest gets the message and the menu |
| Guest leaves through Escape | PASS live: the host plays on and gets the victory page 72 steps later |
| Guest closes the window, guest is killed | As the original: the host waits for ever ("waiting" after 2 s, no step for 30 s) |
| All 7 maps, host alone | PASS live: 12.0 steps per second, 18 men, no crash |
| The same with the original library on one side or on both, and with the file removed | PASS live, all four pairs: random state equal on both sides at steps 500 and 700. The recorded bytes differ only in the start value of the random numbers, port numbers, the times of the orders, and bytes the program never sets |
| Full list: 19 hosts | PASS live: the page looks the same with both |
| Program killed | PASS live, same with both: without its host a guest goes back to the menu; without a guest the host waits |
| All 26 functions beside the original library, 400 messages of up to 6 KB in both directions for each pair | PASS (`tests/net`, needs `HGN_GAME_DIR`) |
| Original library on Wine's sockets against our code, as host and as guest | PASS at the pace of a game. Flooded with messages the original host gets out of step, because of its short reads |
| Without `XIIIGame.dll` and `XIIIConnection.dll`, with `src/match`: ours with ours, original as host, original as guest | PASS live: random state equal on both sides at steps 500 and 700 |
| A hostile guest that sends random and damaged messages for 760 steps | PASS live with three seeds: the host plays on and ends normally. Not a proof that no such message exists |
| Removal by the host | PASS live |
| Three and four players, long matches, the other three modes, limits for time and score | UNVERIFIED |
| Two real computers, whole program under Windows on one of them | UNVERIFIED |
