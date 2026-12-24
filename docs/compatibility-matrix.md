# Compatibility matrix

The status keeps two things apart:

- **Implementation**: *none*; *seeded* = code of the sibling project, not adapted or not checked for this game; *written* = code
  for this game exists.
- **Verification**: *unverified* until a run is recorded in [TEST_RESULTS.md](../TEST_RESULTS.md); *partly* names what was seen.

"Last verified commit" stays empty until the repository has commits and a test ran on one. Reference behaviour comes from the
manual on the disc (in our own words), from the code, or from the files; "to be captured" means that the original has not been
observed yet. Deviations are listed only when they are known: an empty search is not a proof.

## Import

| Feature | Original reference behaviour | Status | Validation method | Known deviations | Remaining work | Source files | Last verified commit |
|---|---|---|---|---|---|---|---|
| BIN/CUE import | InstallShield setup copies the files; music stays on the disc | written, unverified | Import of both sets, manifest | Music is stored as WAV files | Real media run | `src/installer` | – |
| ISO, folder, archive, installed copy | – | written, unverified | Import of each kind | No music from an ISO | Real media run | `src/installer` | – |
| Recognition of editions | – | written, unverified | Hashes of all known files | – | Czech, Polish, Russian | `src/installer/known.cpp` | – |
| Validation and repair | – | written, unverified | Damaged copies | – | Real media run | `src/installer/manifest.cpp` | – |
| Import wizard | – | seeded, unverified | Interface tests, screenshots | – | Pages for discs | `src/launcher/import_wizard.cpp` | – |

## Start, menus, picture

| Feature | Original reference behaviour | Status | Validation method | Known deviations | Remaining work | Source files | Last verified commit |
|---|---|---|---|---|---|---|---|
| Program start | Logo, intro film, main menu | written, partly: main menu reached without a window | Script and pictures | No disc check needed (USA edition) | Window, comparison | `src/runtime`, `src/app` | – |
| Main menu | Player profile, campaign, multiplayer, load, options, exit | written, partly: first page seen | Script through all pages | – | All controls | `src/win32` | – |
| DirectDraw surfaces and flips | 16-bit surfaces, full screen, version 4 interfaces | written, unverified | Pixel comparison | Surfaces lie in normal memory | Comparison, number of surfaces | `src/win32/ddraw.cpp`, `src/win32/pixels.cpp` | – |
| Resolutions | Eight sizes from 640x480 to 1600x1200; the manual names three | written, unverified | Each size in a mission | – | Test above 1024x768 | `src/game/config_file.cpp` | – |
| Isometric map, sprites, order | To be captured | unverified (original code draws) | Pixel comparison | – | Reference pictures | `src/win32/pixels.cpp` | – |
| Vulkan presentation | – | seeded, unverified | Real window, validation layers | – | Run | `src/renderer/vulkan` | – |
| OpenGL presentation | – | seeded, unverified | Same pictures as Vulkan | – | Run | `src/renderer/opengl` | – |
| Window, full screen, scaling | Full screen only | written, unverified | Resizing and focus tests | Windows are an addition | Run | `src/app/layout.h`, `src/app/display.cpp` | – |

## Controls

| Feature | Original reference behaviour | Status | Validation method | Known deviations | Remaining work | Source files | Last verified commit |
|---|---|---|---|---|---|---|---|
| Selection | Click, drag box, Shift adds, Ctrl removes, double click takes the group, `~` takes all | unverified (original code) | Script and guest state | – | Mission test | `src/app/session.cpp`, `src/win32/user32.cpp` | – |
| Orders | Right click for the default order; held for order buttons; Shift queues; Ctrl runs | unverified (original code) | Script and guest state | – | Mission test | the same | – |
| Leaders and groups | Number keys select, Alt and number joins | unverified (original code) | Script and guest state | – | Keyboard layouts | `src/app/keys.cpp` | – |
| Camera scrolling | To be captured | unverified | Speed against reference | – | Edges in windows | `src/app/layout.h` | – |
| Minimap | Left click moves the view, right click sends units | unverified | Script | – | Mission test | `src/app/layout.h` | – |
| Panels, pause menu, chat | Space, Esc, T | unverified | Script | – | Text entry | `src/app/keys.cpp` | – |
| Controller | None | unverified | Private input device | Addition | Decide the mapping | `src/app` | – |

## Simulation and campaign

| Feature | Original reference behaviour | Status | Validation method | Known deviations | Remaining work | Source files | Last verified commit |
|---|---|---|---|---|---|---|---|
| Speed of the simulation | 12 steps per second according to the code | written, unverified | Steps per minute, both programs | – | Measurement | `src/game/timing.cpp`, `src/win32/winmm.cpp` | – |
| Movement, animation, path finding, AI | To be captured | unverified (original code) | Same situations in both programs | – | Reference runs | `Logix.dll`, unmodified | – |
| 11 missions, order and map | Won missions unlock the next one | unverified | Mission table | – | All | – | – |
| Objectives, win, loss | Briefing and film before each mission | unverified | Mission table | – | All | – | – |
| Save and load | From the pause menu and the main menu | unverified | Exchange with the original | Reported fault of the original: missing buildings after loading | All | `src/win32/files.cpp` | – |
| Player profiles, team logos | Name, team, shirt, logo from bitmaps, menu colours | unverified | Create, restart, own bitmap | Stored in the save folder of the host | Test | `src/win32/files.cpp` | – |

## Sound, films, network

| Feature | Original reference behaviour | Status | Validation method | Known deviations | Remaining work | Source files | Last verified commit |
|---|---|---|---|---|---|---|---|
| Sound effects and speech | DirectSound, volume in the options | written, unverified | Recording from a private device | – | Run | `src/win32/dsound.cpp`, `src/audio` | – |
| CD music | Tracks 02 to 10 through MCI, own volume | written, unverified | Recording, all tracks | Files instead of a disc | Run | `src/win32/winmm.cpp` | – |
| Films with subtitles | Indeo 5, 12 pictures per second, stereo sound; click or Esc skips | written, partly: the intro film is opened and ends | All films, sound in step | – | Run | `src/win32/amstream.cpp`, `src/video` | – |
| LAN game | TCP/IP, up to 4 players, 7 maps, 4 kinds of game, chat | written, unverified | Two instances | – | All | `src/win32/winsock.cpp` | – |

## Launcher and product

| Feature | Original reference behaviour | Status | Validation method | Known deviations | Remaining work | Source files | Last verified commit |
|---|---|---|---|---|---|---|---|
| Settings | Separate Windows program for size, sound, debug and graphics options | seeded, unverified | Interface tests | Replaced by the launcher | Options of this game | `src/launcher` | – |
| Classic and Enhanced | – | seeded, unverified | Equal simulation, picture comparison | Enhanced is an addition | Define for this game | `src/core/config.cpp` | – |
| Languages | One language per edition | seeded, unverified | Interface tests | – | Texts | `src/launcher/i18n` | – |
| Diagnostics, self-test | `Debug.txt` in debug mode | seeded, unverified | Command line tests | – | Adapt | `src/app/diagnostics.cpp` | – |
| AppImage | – | seeded, unverified | Clean system | – | Build | `packaging` | – |
