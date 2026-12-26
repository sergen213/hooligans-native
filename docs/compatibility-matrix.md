# Compatibility matrix

The status keeps two things apart:

- **Implementation**: *seeded* = code of the sibling project, not checked for this game; *written* = code for this game exists; *original
  code* = the original program does it, the host only passes on input, pictures and files.
- **Verification**: *verified*, *partly* (says what was seen) or *unverified*. Results are in [TEST_RESULTS.md](../TEST_RESULTS.md).

In the last column, `→ abc1234` means: run on the working tree before that commit. A hash without an arrow means that the source code was
that of the commit. Reference behaviour comes from the manual on the disc (in our own words), from the code, or from the original under Wine
([reference-baseline.md](reference-baseline.md)). Deviations are listed only when they are known: an empty search is not a proof.

All runs used one computer with an NVIDIA card. Except for the owner's own sessions on a visible desktop, none had a loudspeaker.

## Import

| Feature | Original reference behaviour | Status | Validation method | Known deviations | Remaining work | Source files | Last verified commit |
|---|---|---|---|---|---|---|---|
| BIN/CUE import | InstallShield setup copies the files; music stays on the disc | written, verified | Import of both discs, lengths of all tracks | Music is stored as WAV files; the silent lead-in of track 02 is left out | CD-ROM drive | `src/installer` | `90f4697` |
| ISO, folder, ZIP, installed copy | – | written, verified | Import of each kind, comparison of all files | No music from an ISO | Real 7z and RAR files | `src/installer` | `90f4697`; ZIP → `f750cde` |
| Recognition of editions | – | written, partly: USA, Europe, RIP, NoCD | Hashes of all known files; mission 1 won with the data of USA, Europe and RIP | Without the USA program some words are ours | Czech, Polish, Russian | `src/installer/known.cpp`, `src/image/player_texts.cpp` | → `f750cde` |
| Validation and repair | – | written, verified | Damaged, missing and additional file | Additional files are only a note | – | `src/installer/manifest.cpp` | `8e28710`; repair `90f4697` |
| Import wizard | – | written, partly: real media by a test program; one import on a visible desktop | Interface tests, pictures | – | File dialogs, drive | `src/launcher/import_wizard.cpp` | → `72216a5` |

## Start, menus, picture

| Feature | Original reference behaviour | Status | Validation method | Known deviations | Remaining work | Source files | Last verified commit |
|---|---|---|---|---|---|---|---|
| Program start | Logos, intro film, main menu | written, verified without a window, in a private one and once on a visible desktop | Script and pictures | Logos and film can be skipped; no disc check needed | Other computers | `src/runtime`, `src/app` | → `4b14241` |
| Main menu | Player profile, campaign, multiplayer, load, options, exit | written, partly: five pages equal to the original pixel by pixel | Comparison with the original under Wine | – | Every control | `src/compare/win32` | → `d2df2b3` |
| DirectDraw surfaces and flips | 16-bit surfaces, full screen, version 4 interfaces | written, partly: menus and mission 1 | Pixel comparison | Surfaces lie in normal memory; no wait for the vertical blank | Other missions; 32-bit mode | `src/compare/win32/ddraw.cpp`, `src/compare/win32/pixels.cpp` | → `d2df2b3` |
| Resolutions | Eight sizes from 640x480 to 1600x1200; the manual names three | written, partly: all missions at 1064x600; others in missions 1 and 11 | Pictures | Any size from 640x480 to 2120x960; menus centred, enlarged to the window with the wide aspect | Multiplayer pages | `src/game/viewport.cpp` | → `65801c4` |
| Isometric map, sprites, order | Outlines of buildings decide the order | written in C++, compared function by function; partly: mission 1 compared | Pixel comparison | None found in mission 1 | Other missions | `src/compare/win32/pixels.cpp` | → `d2df2b3` |
| Vulkan presentation | – | written, partly: menu and mission 1; recovery after a simulated loss of the device | Private window, renderer tests | – | Stable X11 tests, other graphics cards | `src/renderer/vulkan` | → `b6ff54b` |
| OpenGL presentation | – | written, partly: menu and mission 1; recovery after a simulated loss of the device | Private window, renderer tests | – | The same | `src/renderer/opengl` | → `b6ff54b` |
| Window, full screen, scaling | Full screen only | written, partly: full screen, focus, confinement; clicks and orders at scale 1.5 after resizing | Real pointer events, memory of the game | Windows are an addition | 1280x720 picture, 4K, several monitors, X11 | `src/app/layout.h`, `src/app/display.cpp` | → `65801c4` |

## Controls

| Feature | Original reference behaviour | Status | Validation method | Known deviations | Remaining work | Source files | Last verified commit |
|---|---|---|---|---|---|---|---|
| Selection | Click, drag box, Shift adds, Ctrl removes, double click takes the group, `~` takes all | written in C++, compared function by function; partly: click, box, Shift, Ctrl, select all | Private window, memory of the game | – | Double click; same sets as the original | `src/app/session.cpp`, `src/compare/win32/user32.cpp` | → `65801c4` |
| Orders | Right click for the default order; held for order buttons; Shift queues; Ctrl runs | written in C++, compared function by function; partly: move, run, queue, order buttons and those used in missions 1 to 3 | Memory of the game, won missions | – | Remaining orders | the same | → `65801c4` |
| Leaders and groups | Number keys select, Alt and number joins | written in C++, compared function by function; partly: number keys, Alt and number | Script | – | Keyboard layouts | `src/app/keys.cpp` | → `65801c4` |
| Camera scrolling | 62 pixels per step at the default speed, by key and edge | written, partly | Script | Speed adjustable, edge scrolling can be switched off, smooth movement between two steps | Comparison with the original | `src/game/camera.cpp` | → `4c5baa0` |
| Minimap | Left click moves the view, right click sends units | written in C++, compared function by function; partly: left click | Script | – | Right click | `src/app/layout.h` | → `4c5baa0` |
| Panels, mission menu, chat | Space, Esc, T | written in C++, compared function by function; partly: Space, Esc | Script, comparison of the mission menu | – | Chat, text entry | `src/app/keys.cpp` | → `d2df2b3` |
| Pointer | Drawn by the game once per step | written, partly: menu and mission in a private window, scales 1 and 1.5 | Pictures | Can be drawn by the desktop instead | Several monitors | `src/game/cursor.cpp` | → `65801c4` |
| Controller | None | written, partly: simulated controller | SDL virtual joystick | Addition | Real controller, Steam Deck, own button settings | `src/app/display.cpp` | → `65801c4` |

## Simulation and campaign

| Feature | Original reference behaviour | Status | Validation method | Known deviations | Remaining work | Source files | Last verified commit |
|---|---|---|---|---|---|---|---|
| Speed of the simulation | 83 ms per step in missions, 41 ms in menus; slider 158 to 23 ms | written, verified in all 11 missions and with the slider | Counted steps, timer of the original under Wine | Sleeps instead of a busy loop | Different refresh rates | `src/game/timing.cpp` | → `ecaa750` |
| Movement, animation, path finding, AI | C++ (`src/logic`, `src/opponents`) | written in C++, compared function by function; repeatable: 31 scripted runs ended identically; not compared with the original | Same situations in both programs | – | Comparison | `Logix.dll`, unmodified | → `493ce4d` |
| 11 missions, order and map | Won missions unlock the next one | written in C++, compared function by function; partly: all start, 1 opens 2, 2 opens 3, 3 opens 4, 4 opens 5, and so on to 9 opens 10 | Mission table | – | 10 opens 11 | – | `e4f3117` |
| Objectives, win, loss | Briefing and film before each mission | written in C++, compared function by function; partly: missions 1 to 9 and 11 won; 1 to 3, 5, 8, 9 and 11 lost | Ordinary orders by script | – | 10 (not won) | – | see [campaign](campaign-compatibility.md) |
| Save and load | From the mission menu and the main menu | written, partly: missions 1 and 2; exchange with the original in mission 1 | Exchange with the original under Wine | Safe writing with one older version | Other missions, fights | `src/compare/win32/files.cpp`, `src/game/saves.cpp` | → `88c9220` |
| Scenery after loading | Pieces can be missing (fault of the original) | written, partly: repair as an option | Faulty saves with and without the repair | Shown in Enhanced, original behaviour in Classic | Network games, long play | `src/game/patch_set.h` | → `d2df2b3` |
| Player profiles, team logos | Name, team, shirt, logo from bitmaps, menu colours | written in C++, compared function by function; partly: profile and progress kept after a restart | Restart | Stored in the save folder of the host | Creating players, own bitmap | `src/compare/win32/files.cpp` | → `493ce4d` |

## Sound, films, network

| Feature | Original reference behaviour | Status | Validation method | Known deviations | Remaining work | Source files | Last verified commit |
|---|---|---|---|---|---|---|---|
| Sound effects and speech | DirectSound, volume in the options | written, partly: mixer tests only | Test values; **nobody has listened** | No Doppler effect, cones or EAX | Listening, comparison of distances | `src/compare/win32/dsound.cpp`, `src/audio` | `88c9220` |
| CD music | Tracks 02 to 10 through MCI, own volume | written, partly: tracks 06 and 09 equal to the disc, slider works | Output written to a file; **nobody has listened** | Files instead of a disc. Sliders for total and CD volume act on this program only | Other tracks | `src/compare/win32/winmm.cpp`, `src/compare/win32/mixer.cpp` | → `ecaa750` |
| Films with subtitles | Indeo 5, 12 pictures per second, stereo sound; click or Esc skips | written, partly: all decode; intro and mission films open and can be skipped | Decoder comparison, script | Slow computers skip pictures | To the end, sound in step | `src/compare/win32/amstream.cpp`, `src/video` | → `90f6b1a` |
| LAN game | TCP/IP, up to 4 players, 7 maps, 4 kinds of game, chat | written, partly: two programs on one computer, one kind of game; all maps load | Equal state on both sides | A vanished guest stops the match, as in the original | Two computers, real network, three kinds of game, 3 and 4 players | `src/compare/win32/winsock.cpp` | → `f750cde` |

## Launcher and product

| Feature | Original reference behaviour | Status | Validation method | Known deviations | Remaining work | Source files | Last verified commit |
|---|---|---|---|---|---|---|---|
| Settings | Separate Windows program for size, sound, debug and graphics options | written, partly | Interface tests | Replaced by the launcher | Use on a visible desktop | `src/launcher` | → `ecaa750` |
| Classic and Enhanced | – | written, partly: missions 1 to 3 end identically with native pointer and scenery repair, 4:3 picture | Test suite, campaign script | Enhanced is an addition | The same with the wide picture | `src/core/config.cpp` | → `3a84db5` |
| Languages | One language per edition | launcher written in English, German, Turkish; partly | Interface tests, `--language` | The game itself stays English | Native speakers | `src/launcher/i18n` | → `bcd3b01` |
| Diagnostics, self-test | `Debug.txt` in debug mode | written, partly: 7 checks passed; Vulkan failed for lack of a window | Self-test through the launcher, overlay in a mission | – | On a visible desktop | `src/app/diagnostics.cpp` | → `72216a5` |
| AppImage | – | written, partly: import to won missions in a clean Ubuntu 24.04 and openSUSE Leap 15.6 (glibc 2.38); upgrade from an older image | `packaging/smoke-test.sh` | – | Window, other distributions | `packaging` | image `3a84db5` |
