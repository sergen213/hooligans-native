# Research in our own repositories

State of 2026-12-23. What we take from each component is in [reusable-components.md](reusable-components.md); projects of
other people are in [external-research.md](external-research.md).

All clones were only read. Most lie in `.references/` of the sibling project PizzaConnection2; `ChickenRun-Linux` and
`pizza2-native` were cloned to this project's own `.references/`. Both folders are ignored by Git.

**Licence**, as read from the licence file of each clone: **GPL** = GNU GPL version 3; **SA** = "source-available, not open
source", all rights reserved by sergen213; **none** = no licence file. The owner of all of them is the owner of this
project, but code under SA or without a licence may enter this GPL-3.0 repository only after he has agreed.

**Depth**: *source* = the files named here were opened for this project; *listed* = only the file list and the licence were
checked here, the remark comes from the sibling project's committed research
(`docs/github-research.md` in `pizza2-native`).

## Repositories that matter for this game

| Repository | Commit | Licence | Depth | What it has for us |
|---|---|---|---|---|
| [pizza2-native](https://github.com/sergen213/pizza2-native) | `9fb5dc5833c4` (this tree was seeded from `a1599af`) | GPL | source | The same architecture: original 32-bit code in our process, Win32 imports in C++, launcher, tests, packaging |
| [hotrod-native](https://github.com/sergen213/hotrod-native) | `1900dc56a494` | GPL | source | Import of an InstallShield disc without outside tools, LAN session search, canvas mapping, FFmpeg film decoder |
| [ChickenRun-Linux](https://github.com/sergen213/ChickenRun-Linux) (private) | `e5c3dcabe23e` | none | source | CUE and CCD import with CD audio tracks, music from ripped tracks instead of the CD |
| [joan-native](https://github.com/sergen213/joan-native) | `8709901dbf12` | SA | source | A working real-time strategy mode: selection, groups, edge scrolling, minimap orders; scripted mission runs |
| [golazo99](https://github.com/sergen213/golazo99) | `78052d0f6051` | GPL | source | UDP transport with a fault simulator, two-process network test, ISO reader, frame limiter, update page |
| [pusu-uyanis-linux](https://github.com/sergen213/pusu-uyanis-linux) | `990d65c3597e` | SA | source | Raw CD sectors with error check, BIN/CUE inside a ZIP |
| [kabus22-linux](https://github.com/sergen213/kabus22-linux) | `2b30b1663913` | SA | source | Source detection, repair and rollback of an installation |

## The others

| Repository | Commit | Licence | Depth | Remark |
|---|---|---|---|---|
| [worldcup98-native](https://github.com/sergen213/worldcup98-native) | `568a634e1787` | SA | source | `app/video.hpp` plays EA's own film format; nothing for Indeo. Case-insensitive game folder lookup |
| [openunderworld](https://github.com/sergen213/openunderworld) | `467400c2800e` (upstream was at `e21296b57cbc`) | SA | source | Signed updater with journal and rollback, `src/update/Update.hpp`; container recipe for the AppImage |
| [ikv-linux](https://github.com/sergen213/ikv-linux) | `047bd84bd905` | SA | listed | Client and server of an online game; launcher updates |
| [etiyami](https://github.com/sergen213/etiyami) | `3234fd6595af` | SA | listed | Setup that tracks which files it owns; updater |
| [toyota-trafik-oyunu](https://github.com/sergen213/toyota-trafik-oyunu) | `52d514669d5c` | SA | listed | Text recording of input for replays |
| [citroen-c4-robot-linux](https://github.com/sergen213/citroen-c4-robot-linux) | `c05095e9df44` | SA | listed | Licence inventory per bundled library |
| [supercan-linux](https://github.com/sergen213/supercan-linux) | `65a5c4acb00a` | SA | listed | Notes on x87 results; not needed, because the original code runs unchanged here |
| [bugs-bunny-time-linux](https://github.com/sergen213/bugs-bunny-time-linux) | `41f234893347` | SA | listed | Comparison with the original tick by tick under Wine |
| [openanniversary](https://github.com/sergen213/openanniversary) | `441eda154b94` | SA | listed | 3D engine; nothing beyond hotrod-native |
| [sotr-native](https://github.com/sergen213/sotr-native) | `3e7d7a63feb5` (upstream was at `5126bf18669f`) | none | listed | Vulkan layer for another game; not applicable |

`gh repo list sergen213` shows no other repository about old Windows games. `openunderworld-editor`, `xenia-linux-manager` and
`discobreaker` were checked by their README and are not relevant.

## Findings by subject

**Selection and camera.** joan-native is the only repository with a real-time strategy mode. The code is new code that
imitates another game: press, drag and double click start at `src/engine/game_camera_rts.cpp:855`, edge scrolling at 399,
minimap orders at 486. Hooligans does all this itself inside the original program, so only two ideas carry over: clicks on
the interface must never reach the map, and the wide-screen picture must not cut the drag rectangle at the old 4:3 border
(`src/engine/hud_rts.cpp:43`).

**Disc import.** Three repositories read discs, none covers ours completely. hotrod-native reads ISO, ZIP and InstallShield
cabinets in the process but no raw sectors. ChickenRun-Linux reads raw sectors and audio tracks but expects one image file
for all tracks and calls an `unshield` program. pusu-uyanis-linux checks raw sectors but accepts only one track. Our discs
have one file per track, so positions in the CUE sheet count from the start of each file.

**CD music.** ChickenRun-Linux replaces CD tracks with WAV files made from the disc image (`game/compat/dc_music.c`,
mapping in `docs/formats/music.md`). It also records that a music pack from the internet had wrong tracks: rip the user's
own disc, never trust a pack.

**Films.** No repository has a DirectShow replacement. hotrod-native (`src/media/video.cpp`) and joan-native
(`src/engine/video_player.cpp`) decode with the FFmpeg libraries and use the sound as the clock. The DirectShow objects this
game uses are new work in `src/compare/win32/amstream.cpp`.

**Network.** No repository implements Winsock for a guest program. hotrod-native shows the Linux trap for LAN search: a
datagram to 255.255.255.255 leaves through one interface only, so it also sends to the broadcast address of every
interface and to loopback (`src/net/session.cpp:90` and `:176`). golazo99 has the test we need: two processes on loopback
that must end with the same state hash (`tests/net_two_process.sh`).

**Updates.** Eleven repositories contain an update check or updater. For an AppImage the simplest one is enough: ChickenRun-Linux
(`engine/launcher/update.hpp`) only reports that a new release exists. golazo99 (`launcher/src/updates.cpp`) replaces the
AppImage after a checksum test and avoids GitHub's API limit by reading the redirect of `releases/latest`. The
seeded launcher has no update function.

**Executing original code.** Only pizza2-native does this. Its predecessor for the idea, ChickenRun-Linux, compiles recovered
source instead.

## Lessons that apply here

- Images built on a current Arch system need the newest glibc. Release images are built in an Ubuntu 24.04 container.
- An AppImage that relied on Ubuntu's system libraries failed on CachyOS: bundle everything except drivers.
- FFmpeg packages of distributions are often GPL builds with many dependencies. The film decoder needs only a small build.
- `scripts/reference/paths` and the click paths of the seeded tree belong to Pizza Connection 2. They are templates only.
