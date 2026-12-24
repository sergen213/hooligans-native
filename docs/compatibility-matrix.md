# Compatibility matrix

The status keeps two things apart:

- **Implementation**: *seeded* = code of the sibling project, not checked for this game; *written* = code for this game exists; *original
  code* = the original program does it, the host only passes on input, pictures and files.
- **Verification**: *verified*, *partly* (says what was seen) or *unverified*. Results are in [TEST_RESULTS.md](../TEST_RESULTS.md).

In the last column, `→ abc1234` means: run on the working tree before that commit. A hash without an arrow means that the source code was
that of the commit. Reference behaviour comes from the manual on the disc (in our own words), from the code, or from the original under Wine
([reference-baseline.md](reference-baseline.md)). Deviations are listed only when they are known: an empty search is not a proof.

All runs used one computer, an NVIDIA card, and a sound device without a loudspeaker.

## Import

| Feature | Original reference behaviour | Status | Validation method | Known deviations | Remaining work | Source files | Last verified commit |
|---|---|---|---|---|---|---|---|
| BIN/CUE import | InstallShield setup copies the files; music stays on the disc | written, verified | Import of both discs, lengths of all tracks | Music is stored as WAV files; the silent lead-in of track 02 is left out | CD-ROM drive | `src/installer` | `90f4697` |
| ISO, folder, ZIP, installed copy | – | written, verified | Import of each kind, comparison of all files | No music from an ISO | Real 7z and RAR files | `src/installer` | `90f4697`; ZIP → `f750cde` |
| Recognition of editions | – | written, partly: USA, Europe, RIP, NoCD | Hashes of all known files | Only the USA program is accepted | Czech, Polish, Russian | `src/installer/known.cpp` | → `f750cde` |
| Validation and repair | – | written, partly | Damaged, missing and additional file | Additional files are not reported | Report them | `src/installer/manifest.cpp` | `90f4697` |
| Import wizard | – | written, partly: real media, driven by a test program | Interface tests, pictures | – | By mouse, file dialogs, drive | `src/launcher/import_wizard.cpp` | → `72216a5` |

## Start, menus, picture

| Feature | Original reference behaviour | Status | Validation method | Known deviations | Remaining work | Source files | Last verified commit |
|---|---|---|---|---|---|---|---|
| Program start | Logos, intro film, main menu | written, verified without and in a private window | Script and pictures | Logos and film can be skipped; no disc check needed | Visible desktop | `src/runtime`, `src/app` | → `4b14241` |
| Main menu | Player profile, campaign, multiplayer, load, options, exit | written, partly: five pages equal to the original pixel by pixel | Comparison with the original under Wine | – | Every control | `src/win32` | → `d2df2b3` |
| DirectDraw surfaces and flips | 16-bit surfaces, full screen, version 4 interfaces | written, partly: menus and mission 1 | Pixel comparison | Surfaces lie in normal memory; no wait for the vertical blank | Other missions; 32-bit mode | `src/win32/ddraw.cpp`, `src/win32/pixels.cpp` | → `d2df2b3` |
| Resolutions | Eight sizes from 640x480 to 1600x1200; the manual names three | written, partly: 800x600, 1024x768 and four other sizes | Pictures of mission 1 | Any size from 640x480 to 2120x960; menus centred | Other missions, multiplayer pages | `src/game/viewport.cpp` | → `4c5baa0` |
| Isometric map, sprites, order | Outlines of buildings decide the order | original code; partly: mission 1 compared | Pixel comparison | None found in mission 1 | Other missions | `src/win32/pixels.cpp` | → `d2df2b3` |
| Vulkan presentation | – | written, partly: menu and mission 1 | Private window, renderer tests | – | Stable X11 tests, other graphics cards | `src/renderer/vulkan` | → `ecaa750` |
| OpenGL presentation | – | written, partly: menu and mission 1 | Private window, renderer tests | – | The same | `src/renderer/opengl` | → `ecaa750` |
| Window, full screen, scaling | Full screen only | written, partly: fixed window, pointer exact at scale 1, 1.25 and 1.5 in the menu | Real pointer events | Windows are an addition | Resizing, full screen, focus, scales in a mission | `src/app/layout.h`, `src/app/display.cpp` | → `c14c6bf` |

## Controls

| Feature | Original reference behaviour | Status | Validation method | Known deviations | Remaining work | Source files | Last verified commit |
|---|---|---|---|---|---|---|---|
| Selection | Click, drag box, Shift adds, Ctrl removes, double click takes the group, `~` takes all | original code; partly: click and box | Script, pictures | – | Shift, Ctrl, double click; same sets as the original | `src/app/session.cpp`, `src/win32/user32.cpp` | → `4c5baa0` |
| Orders | Right click for the default order; held for order buttons; Shift queues; Ctrl runs | original code; partly: move and order buttons | Script, pictures | – | Queue, run, all other orders | the same | → `4c5baa0` |
| Leaders and groups | Number keys select, Alt and number joins | original code; partly: number keys | Script | – | Alt, keyboard layouts | `src/app/keys.cpp` | → `4c5baa0` |
| Camera scrolling | 62 pixels per step at the default speed, by key and edge | written, partly | Script | Speed adjustable, edge scrolling can be switched off | Comparison with the original | `src/game/camera.cpp` | → `4c5baa0` |
| Minimap | Left click moves the view, right click sends units | original code; partly: left click | Script | – | Right click | `src/app/layout.h` | → `4c5baa0` |
| Panels, mission menu, chat | Space, Esc, T | original code; partly: Space, Esc | Script, comparison of the mission menu | – | Chat, text entry | `src/app/keys.cpp` | → `d2df2b3` |
| Pointer | Drawn by the game once per step | written, partly: menu in a private window, mission headless | Pictures | Can be drawn by the desktop instead | Mission in a window, confinement | `src/game/cursor.cpp` | → `c14c6bf` |
| Controller | None | seeded, unverified | Private input device | Addition | All | `src/app` | – |

## Simulation and campaign

| Feature | Original reference behaviour | Status | Validation method | Known deviations | Remaining work | Source files | Last verified commit |
|---|---|---|---|---|---|---|---|
| Speed of the simulation | 83 ms per step in missions, 41 ms in menus; slider 158 to 23 ms | written, verified in all 11 missions and with the slider | Counted steps, timer of the original under Wine | Sleeps instead of a busy loop | Different refresh rates | `src/game/timing.cpp` | → `ecaa750` |
| Movement, animation, path finding, AI | Part of the original program | original code, unverified | Same situations in both programs | – | Comparison | `Logix.dll`, unmodified | – |
| 11 missions, order and map | Won missions unlock the next one | original code; partly: all start, 1 opens 2 | Mission table | – | 2 to 11 | – | → `88c9220` |
| Objectives, win, loss | Briefing and film before each mission | original code; partly: mission 1 won and lost, mission 2 lost | Ordinary orders by script | – | 2 to 11 | – | → `88c9220` |
| Save and load | From the mission menu and the main menu | written, partly: missions 1 and 2; exchange with the original in mission 1 | Exchange with the original under Wine | Safe writing with one older version | Other missions, fights | `src/win32/files.cpp`, `src/game/saves.cpp` | → `88c9220` |
| Scenery after loading | Pieces can be missing (fault of the original) | written, partly: repair as an option | Faulty saves with and without the repair | Shown in Enhanced, original behaviour in Classic | Network games, long play | `src/game/patch_set.h` | → `d2df2b3` |
| Player profiles, team logos | Name, team, shirt, logo from bitmaps, menu colours | original code; partly: profile and progress kept after a restart | Restart | Stored in the save folder of the host | Creating players, own bitmap | `src/win32/files.cpp` | → `88c9220` |

## Sound, films, network

| Feature | Original reference behaviour | Status | Validation method | Known deviations | Remaining work | Source files | Last verified commit |
|---|---|---|---|---|---|---|---|
| Sound effects and speech | DirectSound, volume in the options | written, partly: mixer tests only | Test values; **nobody has listened** | No Doppler effect, cones or EAX | Listening, comparison of distances | `src/win32/dsound.cpp`, `src/audio` | `88c9220` |
| CD music | Tracks 02 to 10 through MCI, own volume | written, partly: tracks 06 and 09 equal to the disc, slider works | Output written to a file; **nobody has listened** | Files instead of a disc | Other tracks | `src/win32/winmm.cpp`, `src/win32/mixer.cpp` | → `ecaa750` |
| Films with subtitles | Indeo 5, 12 pictures per second, stereo sound; click or Esc skips | written, partly: all decode; intro and mission films open and can be skipped | Decoder comparison, script | Slow computers skip pictures | To the end, sound in step | `src/win32/amstream.cpp`, `src/video` | → `90f6b1a` |
| LAN game | TCP/IP, up to 4 players, 7 maps, 4 kinds of game, chat | written, partly: two programs on one computer, one kind of game; all maps load | Equal state on both sides | A vanished guest stops the match, as in the original | Two computers, real network, three kinds of game, 3 and 4 players | `src/win32/winsock.cpp` | → `f750cde` |

## Launcher and product

| Feature | Original reference behaviour | Status | Validation method | Known deviations | Remaining work | Source files | Last verified commit |
|---|---|---|---|---|---|---|---|
| Settings | Separate Windows program for size, sound, debug and graphics options | written, partly | Interface tests | Replaced by the launcher | Use on a visible desktop | `src/launcher` | → `ecaa750` |
| Classic and Enhanced | – | written, partly: a test guards that only presentation changes | Test suite; repair compared | Enhanced is an addition | Same simulation in a longer game | `src/core/config.cpp` | → `ecaa750` |
| Languages | One language per edition | launcher written in English, German, Turkish; partly | Interface tests, `--language` | The game itself stays English | Native speakers | `src/launcher/i18n` | → `bcd3b01` |
| Diagnostics, self-test | `Debug.txt` in debug mode | written, partly: 7 checks passed; Vulkan failed for lack of a window | Self-test through the launcher, overlay in a mission | – | On a visible desktop | `src/app/diagnostics.cpp` | → `72216a5` |
| AppImage | – | written, partly: import to loaded save in a clean Ubuntu 24.04 | `packaging/smoke-test.sh` | – | Image of a clean commit, window, upgrade | `packaging` | image `c14c6bf-dirty` |
