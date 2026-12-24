# Test results

PASS, FAIL, SKIPPED, BLOCKED or UNVERIFIED. A test that did not run is never PASS.

**Commit column.** Much was tested before it was committed. `→ abc1234` means: run on the working tree before that commit, which is
the nearest later one. A hash without an arrow means that the source code was that of the commit.

Machine unless a row says otherwise: Ryzen 7 5700X3D, NVIDIA GTX 1080 Ti (580.196.11), CachyOS, Linux 7.4.0-2. Date: 2026-12-23. The
USA edition was used unless a row names another. "Headless" = no window, pictures taken from the game itself. "Private window" = a real
window in a private KWin session, never on a visible desktop. **Every run had a sound device without a loudspeaker.** Evidence is in
`.local/`, which is not tracked.

## Builds and automated tests

| Test | Result | Commit | Evidence |
|---|---|---|---|
| Build with GCC 16.2, all targets, warnings as errors | PASS, from a copy of the working tree, not a clean checkout | → `ecaa750` | `lead/evidence/vol.txt` |
| Build with Clang, all targets, warnings as errors | PASS; not repeated on later commits | → `8440798` | `report-Packaging.md` |
| Test suite without the renderer tests, with game, discs and saves, GCC | 166 PASS, 1 SKIPPED (Turkish locale not installed), of 167 | → `ecaa750` | `lead/evidence/ctest-full.txt` |
| Complete test suite with Clang | UNVERIFIED: an earlier tree passed, but two test programs were missing from it | → `90f6b1a` | `report-Packaging.md` |
| Runtime, exception, blit and film tests with Clang, address and undefined behaviour sanitizers | PASS: 41 of 41 each | → `90f6b1a` | the same |
| Tests without game files | UNVERIFIED for the whole suite; single groups skipped as intended | | |
| Renderer tests (9 groups, private window) | **Not stable.** In order: 8 of 9 (OpenGL without persistent buffers ran into the time limit); 3 of 4 repeated ones (OpenGL on X11 failed its vsync test); 9 of 9; 7 of 9 (both X11 groups failed: Vulkan could not create a device, `VkResult -3`, and the X connection broke). Other programs occupied the graphics card and the processor | → `ecaa750` | `build/leadq/rend*.txt`, session log |
| Repository check | PASS | `90f4697` | `packaging/check_repository.py` |
| Content gate on package directory and image; planted originals | PASS; all planted files refused | → `90f6b1a` | `report-Packaging.md` |
| GitHub workflows | UNVERIFIED: never run, only linted | | |

## Import

| Test | Result | Commit | Evidence |
|---|---|---|---|
| USA BIN/CUE, command line | PASS: 258 files, 0 problems, 9 tracks of the right length | `90f4697` | `Research/logs` |
| USA ISO | PASS: 249 files, equal to the CUE import; the missing music is named, exit code 9 | `90f4697` | the same |
| European BIN/CUE | PASS: 256 files, 9 tracks; the program is refused because of SafeDisc, exit code 8 | `90f4697` | the same |
| Copied game folder, and one with other letter case | PASS: same files as the CUE import | `90f4697` | the same |
| USA and European ZIP; RIP ZIP | PASS; RIP reported as incomplete, its program not copied | → `f750cde` | `report-Installer.md` |
| RIP or European import completed from the USA disc | PASS: complete | → `f750cde` | the same |
| NoCD ZIP | PASS: refused | → `f750cde` | the same |
| Cancelled import | PASS: nothing left behind | → `f750cde` | the same |
| Damaged images and setup headers, full disk | PASS with made-up files only | → `ecaa750` | test suite |
| Verification | PASS: a changed and a missing file are named. **An additional file is not reported** | `90f4697` | `Research/logs` |
| Repair | PASS: both files restored, an extra file, saves and settings untouched | `90f4697` | the same |
| Reimport with `--replace` | PASS: player file, save and settings unchanged | `90f4697` | the same |
| Import wizard: USA ISO with cancel and added music, RIP, Europe, Europe completed from the USA disc | PASS, driven by a test program without a window | → `72216a5` | `report-Launcher.md` |
| Launcher starts the completed European copy | PASS: intro film seen, exit code 0; started with `--skip-launcher`, not with the button | → `72216a5` | the same |
| Native file dialogs, repair and "Import again" by mouse with real media, real saves | UNVERIFIED | | |
| CD-ROM drive | UNVERIFIED: none available | | |

## Start and menus

| Test | Result | Commit | Evidence |
|---|---|---|---|
| Logos, intro film, main menu, clean exit, first start without saves | PASS, headless | → `4b14241` | `lead/run` |
| Menu in a private window, Vulkan and OpenGL | PASS | → `4b14241` | `win2.png`, `gl-menu.png` |
| Main menu, campaign, multiplayer, load and options page against the original under Wine | PASS: 0 different pixels at 800x600 | → `d2df2b3` | [docs/reference-baseline.md](docs/reference-baseline.md) |
| Player page against the original | 225 different pixels; the pointer starts at another place | → `d2df2b3` | `report-Reference.md` |
| Every control of every menu page | UNVERIFIED | | |
| Wide pictures 1280x720, 1720x720, 2096x590 and 1280x960: menu, briefing, film, mission 1 | PASS by looking at the pictures, headless | → `4c5baa0` | [docs/rendering-analysis.md](docs/rendering-analysis.md) |

## Missions

Details: [docs/campaign-compatibility.md](docs/campaign-compatibility.md).

| Mission | Starts | Goal page | Won | Lost | Saved and loaded | Commit |
|---|---|---|---|---|---|---|
| 1 | PASS | PASS | PASS, mission 2 opens and stays open after a restart | PASS, mission 2 stays closed | PASS | → `f750cde`; won and lost → `88c9220` |
| 2 | PASS | PASS | UNVERIFIED: two attempts were lost, more are running | PASS, mission 3 stays closed | works, state only roughly compared | → `f750cde`; lost and saved → `88c9220` |
| 3 to 11 | PASS | PASS | UNVERIFIED | UNVERIFIED | UNVERIFIED | → `f750cde` |

"Starts" = about 20 seconds without orders, headless. Missions 3 to 11 were opened with a changed player file. That proves loading,
not that the campaign can be played through.

| Test | Result | Commit | Evidence |
|---|---|---|---|
| Script that wins mission 1 (`tests/saves/scripts/victory.txt`) | Won 3 of 4 finished runs. The reason for the lost one was not traced | → `ecaa750` | `Gameplay/play` |
| Mission 1 against the original, still pictures | 0.15 to 1.3 % different pixels; two runs of the original differ by 0.25 to 0.83 %. In three pictures examined closely only moving things differ | → `d2df2b3` | [docs/reference-baseline.md](docs/reference-baseline.md) |
| Start of mission 3 against the original | Same scenery in the visible part | → `d2df2b3` | the same |

## Saves

| Test | Result | Commit | Evidence |
|---|---|---|---|
| Mission 1: save, play on, load in the same and in a new process | PASS: step, things, money and men as saved | → `f750cde` | [docs/save-compatibility.md](docs/save-compatibility.md) |
| Saves of the original under Wine loaded here, and ours loaded there | PASS for loading, mission 1 only. Both programs show the same missing scenery | → `d2df2b3` | [docs/reference-baseline.md](docs/reference-baseline.md) |
| Optional repair of missing scenery, two faulty saves | PASS: roof and bench visible | → `d2df2b3` | `lead/evidence/scen.txt` |
| F3 in a mission | Looks for `save0.x13`, does not find it, the mission goes on | → `c14c6bf` | `lead/run/f3.log` |
| Saves in fights and during events, missions 3 to 11, saves made on Windows | UNVERIFIED | | |

## Input, display, sound, films

| Test | Result | Commit | Evidence |
|---|---|---|---|
| Selection by click and box, order, order menu, minimap jump, leader key, Space, Esc, scrolling by key and edge | PASS in mission 1, headless, by looking at the pictures | → `4c5baa0` | [docs/input-analysis.md](docs/input-analysis.md) |
| Shift, Ctrl, Alt, double click, queued orders, `~`, comparison of the selected units with the original | UNVERIFIED | | |
| Pointer position with real pointer events, desktop scale 1, 1.25 and 1.5 | PASS: 36 of 36 points each, **main menu only**, private window | → `c14c6bf` | `lead/run/ri-*.txt` |
| Mission 1 in a private window | PASS with OpenGL and with Vulkan (4:3) | OpenGL → `4b14241`, Vulkan → `d2df2b3` | `gl-play.png`, `ov.png` |
| Resizing, full screen, focus loss, several monitors, visible desktop | UNVERIFIED | | |
| CD music against the disc | PASS for tracks 06 and 09: correlation 0.9999, level 100 %. Mixed output written to a file | → `88c9220` | [docs/audio-analysis.md](docs/audio-analysis.md) |
| Click at the start of sounds | Fixed; tests for the mixer | `88c9220` | `tests/audio` |
| Volume sliders of the game | PASS for CD music: level follows the slider and is remembered after a restart | → `ecaa750` | `lead/evidence/vol.txt` |
| Listening to sound and music | UNVERIFIED: nobody has done it | | |
| All 76 films of both discs through the decoder | PASS: the small FFmpeg build gives the same bytes as FFmpeg 9.1 | → `90f6b1a` | `report-Packaging.md` |
| Films to their end inside the game, sound in step | UNVERIFIED | | |

## Timing and long runs

| Test | Result | Commit | Evidence |
|---|---|---|---|
| Steps per second in all 11 missions | PASS: 11.8 to 12.07; original under Wine 11.8 to 12.0 | → `f750cde` | [docs/timing-analysis.md](docs/timing-analysis.md) |
| Game speed slider, left end | PASS: 6.33 steps per second in both programs | → `ecaa750` | `lead/evidence/speed.txt` |
| Game speed slider, right end | 38.3 here, 33.0 for the original on a busy machine; the slider was not quite at the end | → `ecaa750` | the same |
| Same speed at different refresh rates | UNVERIFIED | | |
| Long session | UNVERIFIED | | |

## Multiplayer

Details: [docs/multiplayer-compatibility.md](docs/multiplayer-compatibility.md).

| Test | Result | Commit | Evidence |
|---|---|---|---|
| Two instances on one computer, private network: search, join, Last Man on map 2 | PASS: equal state at all 45 compared steps | → `f750cde` | `Gameplay` |
| Host leaves; guest leaves with Escape | PASS | → `f750cde` | the same |
| Guest closes the window or is killed | Host waits for ever, as the original's code does | → `f750cde` | the same |
| All 7 maps, host alone | PASS | → `f750cde` | the same |
| The other three kinds of game, three or four players, limits, long matches | UNVERIFIED | | |
| Two computers, any real network, a match with the original | UNVERIFIED | | |

## Packages

| Test | Result | Commit | Evidence |
|---|---|---|---|
| Container build with bubblewrap | PASS | image `0.1.0-dev.c14c6bf-dirty` | `dist/` |
| Image in a clean Ubuntu 24.04 without Wine: launcher starts, BIN/CUE import, verification, mission 1, save, restart, load | PASS without window, graphics card and sound device | the same image | `build/smoke-test` |
| Image of a clean commit | UNVERIFIED: none built. Changes after about 22:11 are not in the tested image | | |
| podman, docker, glibc 2.38, other distributions, upgrade from an older image | UNVERIFIED | | |
