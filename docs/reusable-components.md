# Reusable components

Components of our own repositories and of outside projects, and what this project does with them. Paths are inside the named
repository at the named commit; every path was checked to exist there on 2026-12-23. Overview and licences:
[github-research.md](github-research.md).

**Licences.** This project is GPL-3.0. Code under GPL-3.0 (pizza2-native, hotrod-native, golazo99) may be copied with its
notices. SA ("all rights reserved") and "none" mean: read for ideas, copy only with the owner's agreement to publish it under
GPL-3.0.

**Suitability**: *seeded* = already in this tree; *use* = fits, may be copied; *reference* = approach or facts only;
*rejected* = looked suitable and is not.

## Runtime and platform

| Component | Repository, commit, file | Licence | Purpose | Dependencies | Adaptation needed | Suitability |
|---|---|---|---|---|---|---|
| Guest runtime | pizza2-native `a1599af` `src/runtime` | GPL-3.0 | Maps a 32-bit program into a 64-bit process, threads, exceptions, hooks | none | Several modules with relocations and C++ exports instead of one file | seeded |
| Win32 layer | pizza2-native `a1599af` `src/win32` | GPL-3.0 | Native kernel32, user32, gdi32, DirectDraw, DirectSound, winmm | SDL3 | DirectDraw 4, CD audio, DirectShow streams and Winsock are new | seeded |
| Renderer | pizza2-native `a1599af` `src/renderer` | GPL-3.0 | One canvas with Vulkan and OpenGL behind it | SDL3, Vulkan headers | Follow the resolution of the game | seeded |
| Frame limiter | golazo99 `78052d0f6051` `renderer/include/f99/renderer/frame_pacer.hpp` | GPL-3.0 | Even deadlines without a burst after a stall | none | Spins for the last part of a frame; measure on battery | use |
| Window mapping | hotrod-native `1900dc56a494` `src/render/canvas.h` | GPL-3.0 | One rectangle for drawing and for the pointer | glm | None; `src/app/layout.h` already has this role | reference |

## Selection, camera, input

| Component | Repository, commit, file | Licence | Purpose | Dependencies | Adaptation needed | Suitability |
|---|---|---|---|---|---|---|
| RTS mouse handling | joan-native `8709901dbf12` `src/engine/game_camera_rts.cpp` | SA | Selection box, double click, groups, edge scrolling, minimap orders | glm, SDL3, its own world model | The original program does this here | reference for test cases |
| RTS input test | joan-native `8709901dbf12` `tests/engine/game_camera_test.cpp` | SA | Selects by box, orders with the right button, checks the result | its engine | Drive the guest with a script instead | reference |
| Scripted missions | joan-native `8709901dbf12` `src/game/autopilot_plan.hpp` | SA | One plan per mission proves that objectives advance | its engine | Would need the state of the original simulation | reference |
| Input recording | toyota-trafik-oyunu `52d514669d5c` `src/app/diagnostics.cpp` | SA | Input as text for replays | none | The game runs on wall time; a replay is not exact | reference |

## Media import

| Component | Repository, commit, file | Licence | Purpose | Dependencies | Adaptation needed | Suitability |
|---|---|---|---|---|---|---|
| Disc import | hotrod-native `1900dc56a494` `src/install/game_import.cpp` | GPL-3.0 | ISO 9660, ZIP and InstallShield cabinets in the process | zlib, libunshield | No raw sectors; other file groups | use for the ISO part |
| libunshield 1.6.2 | hotrod-native `1900dc56a494` `third_party/unshield` | MIT; `md5/md5c.c` under RSA's own terms | InstallShield cabinets | zlib; OpenSSL or the RSA file | Leave the RSA file out, use OpenSSL | not taken: the installer has its own cabinet reader, the format knowledge comes from unshield |
| CUE and audio tracks | ChickenRun-Linux `e5c3dcabe23e` `engine/launcher/importer.cpp` | none | CUE, CCD, 2352-byte sectors, audio tracks to WAV | libarchive, `unshield` program | One file per track; no outside program | reference |
| CD audio script | ChickenRun-Linux `e5c3dcabe23e` `tools/crtools/cdda.py` | none | The same in Python | Python | Check tool only | reference |
| Sector check | pusu-uyanis-linux `990d65c3597e` `src/importer.cpp` | SA | EDC and ECC of MODE1/2352 sectors, images inside ZIP files | libarchive, libmsi | More than one track | reference |
| Safe extraction | golazo99 `78052d0f6051` `assets/src/iso.cpp` | GPL-3.0 | Refuses unsafe names, resumes, renames when complete | libarchive | Other folder | use |
| Repair and rollback | kabus22-linux `2b30b1663913` `installer/setup.cpp` | SA | Verifies, repairs and restores an installation | libarchive, FFmpeg | Much larger than needed | reference |

## Sound and films

| Component | Repository, commit, file | Licence | Purpose | Dependencies | Adaptation needed | Suitability |
|---|---|---|---|---|---|---|
| Tracks instead of a CD | ChickenRun-Linux `e5c3dcabe23e` `game/compat/dc_music.c` | none | Plays track files, also without a sound device | SDL3, vorbisfile | The game uses MCI, not this interface | reference |
| Film decoder | hotrod-native `1900dc56a494` `src/media/video.cpp` | GPL-3.0 | AVI with FFmpeg | libavformat, libavcodec, libswscale | Films need Indeo 5 and sound | reference; own version in `src/video` |
| Film with sound clock | joan-native `8709901dbf12` `src/engine/video_player.cpp` | SA | Picture follows the played sound | FFmpeg | The game asks for a picture at each step | reference |
| EA film player | worldcup98-native `568a634e1787` `app/video.cpp` | SA | Another format | Vulkan | – | rejected |

## Network

| Component | Repository, commit, file | Licence | Purpose | Dependencies | Adaptation needed | Suitability |
|---|---|---|---|---|---|---|
| LAN search | hotrod-native `1900dc56a494` `src/net/session.cpp` | GPL-3.0 | Broadcast on every interface and loopback | none | Belongs behind the guest's `sendto` | use, if the game searches by broadcast |
| Two-process test | golazo99 `78052d0f6051` `tests/net_two_process.sh` | GPL-3.0 | Host and client on loopback, equal state hashes | its game | Hash the state of `Logix.dll` | use as pattern |
| Fault simulator | golazo99 `78052d0f6051` `net/include/f99/net/transport.hpp` | GPL-3.0 | Loses, doubles and reorders datagrams | none | Only for UDP traffic | reference |
| Session layers | golazo99 `net/src/session.cpp`, hotrod-native `src/net/protocol.cpp` | GPL-3.0 | New protocols for new engines | – | The original protocol must stay | rejected |

## Launcher, updates, packaging

| Component | Repository, commit, file | Licence | Purpose | Dependencies | Adaptation needed | Suitability |
|---|---|---|---|---|---|---|
| Launcher | pizza2-native `a1599af` `src/launcher` | GPL-3.0 | Import wizard, settings, diagnostics | Qt 6 | Texts, pages and import sources of this game | seeded |
| Update notice | ChickenRun-Linux `e5c3dcabe23e` `engine/launcher/update.cpp` | none | Reports a newer release, changes nothing | HTTPS client | – | reference |
| AppImage update | golazo99 `78052d0f6051` `launcher/src/updates.cpp` | GPL-3.0 | Checks SHA-256 and replaces the AppImage | Qt Network | Names of our files; Qt Network is not linked now | use, if updates are wanted |
| Signed updater | openunderworld `467400c2800e` `src/update/Update.hpp` | SA | Ed25519 signature, journal, rollback | libsodium | – | rejected: too large for one AppImage |
| Packaging | pizza2-native `a1599af` `packaging` | GPL-3.0 | Container build, content gate, licence list, source archive | podman, docker or bubblewrap | Remove innoextract, add FFmpeg | seeded |
| Performance rules | golazo99 `78052d0f6051` `docs/PERFORMANCE.md` | GPL-3.0 | Definitions of average and 1 % low | – | – | followed in [PERFORMANCE.md](../PERFORMANCE.md) |

## Outside projects

| Component | Source | Licence | Purpose | Adaptation needed | Suitability |
|---|---|---|---|---|---|
| Format tools | [HooligansRTS](https://github.com/DiegoNave/HooligansRTS) `4af130543380` `tools/x13.py`, `tools/g13.py`, `tools/hgt.py`, `tools/levelparse.py`, `docs/REVERSE_ENGINEERING.md` | MIT, for code and documents only | Reads the game's containers, pictures and maps | Independent notes: compare before use | reference for formats and for a second opinion |
| Published game page | [diegonave.github.io](https://github.com/DiegoNave/diegonave.github.io) `ab5c7b154180` | none; contains converted game art | – | – | rejected, nothing may be taken |
| Indeo 5 decoder | [FFmpeg](https://github.com/FFmpeg/FFmpeg) `libavcodec/indeo5.c` | LGPL-2.1-or-later | The films | none | used through `src/video` |
| Compatibility entry | [cnc-ddraw](https://github.com/FunkyFr3sh/cnc-ddraw) `279a057ee7e1` `src/config.c`, `src/ddsurface.c` | MIT | Shows that the game creates very many surfaces | – | fact only |
| DirectDraw wrappers | cnc-ddraw, DDrawCompat, dxwrapper | MIT, 0BSD text, zlib style | DirectDraw on Windows or Wine | They need Windows' own libraries | rejected, see [external-research.md](external-research.md) |
