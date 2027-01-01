# Test results

PASS, FAIL, SKIPPED, BLOCKED or UNVERIFIED. A test that did not run is never PASS.

**Commit column.** Much was tested before it was committed. `→ abc1234` means: run on the working tree before that commit, which is
the nearest later one. A hash without an arrow means that the source code was that of the commit.

Machine unless a row says otherwise: Ryzen 7 5700X3D, NVIDIA GTX 1080 Ti (580.196.11), CachyOS, Linux 7.4.0-2. Dates: 2026-12-23 and 24. The
USA edition was used unless a row names another. "Headless" = no window, pictures taken from the game itself. "Private window" = a real
window in a private KWin session (Wayland). **Except for the one desktop session listed under "Input, display, sound, films", no run had a
loudspeaker or a visible desktop.** Evidence is in `.local/`, which is not tracked.

## Release 0.3.1, 2027-01-01

Built from `v0.3.1` (`32ab0cb`) in Ubuntu 24.04 with GCC 14. Headless, no sound device or hardware graphics.

| Test | Result |
|---|---|
| AppImage: recorded victories on maps 1–9 and 11 | PASS: frame, random number, victory and return page matched on all ten. No recording for map 10. |
| AppImage: USA disc on openSUSE Leap 15.6 | PASS: import, save, load on second start and recorded victories 1–5 |
| AppImage: European disc and upgrade from 0.3.0 with USA data on Ubuntu 24.04 | PASS: saves loaded without a new import |
| AppImage: incomplete RIP | PASS: warned about missing content and reached the menu |
| Packaged game and original at 1280×720 | PASS: menu and movie frames matched; edge scrolling changed 93.5% of pixels in each. Moving mission frames differed by up to 2.33%. |
| Standalone and comparison builds: 225 focused tests, including pathfinding on all 11 maps | PASS |
| Recorded mission openings, standalone against comparison build | PASS: same frame, object count and random number in all ten; no function differences reported |
| Menus, saves and two local network peers | PASS: nine picture checks, 222,330-byte saves equal except for time, both load directions, match, leave and removal |
| Package contents and sources | PASS: no PE files or matches to 280,318 sampled code blocks from the four USA binaries. `ReadFile` and `WriteFile` are names of native platform functions, not Windows imports. Bundled library sources verified. |
| GitHub CI, AppImage workflow and download | PASS: GCC, Clang, sanitizers, scripts, package; all four uploaded files byte-identical. Public AppImage checksum and version verified. |
| Hardware Vulkan, audible output, physical controllers and separate computers | UNVERIFIED |

## Release 0.3.0, 2026-12-27

On the published AppImage, built in the container from the tag `v0.3.0` (`e092f46`), without a display or loudspeaker, unless a row says otherwise.

| Test | Result |
|---|---|
| Recorded missions 1 to 9 and 11 with the program of the image | PASS, recorded step and random number. 1 to 5 also on openSUSE Leap 15.6 |
| The same ten missions with all new settings on but easier clicking | PASS, recorded step and random number |
| The same with easier clicking (first image, `66ac449`) | 6 of 10 end as recorded. In missions 3, 6, 7 and 9 recorded clicks take other men; with easier clicking alone these four end the same way |
| `smoke-test.sh`: Leap 15.6 with the USA disc, Ubuntu 24.04 with the European disc and as an upgrade of 0.2.2 | PASS: import, first mission, save, second start |
| `smoke-test.sh --incomplete` with the RIP version | PASS: menu reached |
| Mission 1 in a private window, OpenGL in software | PASS: picture upright, shadows and names of the action menu shown |
| Mission 1, tutorial, Euro icon on the bar and on a shop, original program under Wine beside ours (`43f9d58`) | PASS: both refuse the bar and accept the shop |
| Vulkan, graphics cards, sound by ear, real controllers | UNVERIFIED |
| Contents compared with the original media, sources of bundled libraries | PASS |
| GitHub workflows on `e092f46`: GCC, Clang, sanitizers, scripts, AppImage | PASS |
| Downloaded again and compared with the tested file | PASS, identical |

## Names in the action menu, 2026-12-27

On the working tree before the commit, OpenGL in software, no graphics card.

| What | Result |
|---|---|
| All 18 maps with and without the names, menus opened and used on levels 1, 4, 9 and 11 | PASS: same frame and random number |
| The order given is the one of the bright name: 24 icons on 13 kinds of target by script; house, pub, car, fence, container, ground, own leader and enemy with a real mouse | PASS |
| Setting off against `dfbf095`, levels 4, 9, 10, 11 | PASS: same pixels |
| "Throw bricks", "Place bomb" and the lower border of the view | Unit test only; not seen in a mission |
| Vulkan, network games | UNVERIFIED |

## Six enhancements and fixes for 0.3.0, 2026-12-26

On the working tree before the commit, with the USA edition, headless or in a private window with OpenGL in software, unless a row says otherwise.
Vulkan was not used in a game.

| What | Result |
|---|---|
| All 18 maps, 2560x1440, picture 960 lines high, steps 400, 480 and 600: `9dfd998` Classic, now Classic, now without the six, now with everything | PASS: frame and random number equal in all four, no crash |
| The same runs, Classic pictures against `9dfd998` | PASS: identical on 9 maps. On the other 9 two runs of `9dfd998` differ from each other by as many pixels (animations that follow the clock) |
| Clicks beside walking people, real mouse, `level4` (person marked = person taken) | 133 of 140; 75 of 80 while scrolling; 86 of 89 at zoom 2; 18 of 19 with both |
| Pause of 1, 10 and 60 seconds; about 100 orders in one pause against the same orders in one step | PASS: same frame, random number and saved game (but its clock) |
| Speed keys, steps per second | 6.3, 8.7, 12.0, 22.7, 43.5 |
| 2754 quick saves in one mission | PASS: 17 ms median, 109 ms at most; the mission ends as without |
| 20 loads in a row during fights and during the tutorial, freed memory overwritten | PASS; crashed before the fix |
| `victory.txt` with default settings and with everything on | PASS: step 2699, random number 7868536, as with the original |
| All tests, GCC build without the original | PASS: 252 of 255; 3 skipped. The renderer tests ran on the NVIDIA card, OpenGL and Vulkan |
| Tests of a Clang build that runs the original beside ours, without renderer and installer | 582 of 587 pass, 2 skipped; `play.Play.Sounds`, `platform.Original.Music` and `platform.Original.Sounds` fail, also in `9dfd998` |
| Mission 3, leader and his men killed | PASS: "lost" page; crashed before the fix |
| Zoom: 14 window sizes, 9 pictures, 5 sizes, to the game and back | PASS |
| OpenGL renderer tests with Mesa's software renderer | Wayland: PASS. X11: 2 of 42 fail with and without the change, because software X11 refuses vsync |
| Real graphics cards other than NVIDIA, Vulkan in a game, screens above 60 Hz, network games with smooth movement, a real controller | UNVERIFIED |

## Release 0.2.2, 2026-12-26

On the published AppImage, built in the container from the tag `v0.2.2` (`d7ad503`), without a display or loudspeaker, unless a row says otherwise.

| Test | Result |
|---|---|
| Recorded missions 1 to 9 and 11 with the program of the image | PASS, recorded step and random number. 1 to 5 also on openSUSE Leap 15.6 |
| The same ten missions with smooth scrolling and native pointer switched on | PASS, recorded step and random number. Without a window the view still jumps, so this tests the rules and not the picture |
| `smoke-test.sh`: Leap 15.6 with the USA disc, Ubuntu 24.04 with the European disc and as an upgrade of 0.2.1 | PASS: import, first mission, save, second start |
| `smoke-test.sh --incomplete` with the RIP version | PASS: menu reached |
| Smooth scrolling in a private window, OpenGL in software, 60 Hz, game picture 1704x960 | PASS: 60 pictures per second while scrolling, 12 otherwise |
| Way of the view, the same way → `67ced39` | PASS: at most 16 instead of 62 pixels between two pictures; every step ends on the pixel of the original |
| Picture at the same step with smooth scrolling on and off, after scrolling into a corner and after a click on the mini map → `67ced39` | PASS, identical |
| Functions compared with the original in a scripted mission with scrolling (developer build) → `67ced39` | PASS: 1877 compared, 0 different. The pictures between two steps are off there |
| `play.Play.Sounds` in the developer build | FAIL, also in a build from before this change; not explained yet |
| Smooth scrolling with Vulkan, on a graphics card, above 60 Hz, or with a controller | UNVERIFIED |
| Contents compared with the original media, sources of bundled libraries | PASS |
| GitHub workflows on `d7ad503`: GCC, Clang, sanitizers, scripts, AppImage | PASS |
| Downloaded again and compared with the tested file | PASS, identical |

## Release 0.2.1, 2026-12-26

On the published AppImage, built in the container from the tag `v0.2.1` (`9062ee0`), without a display or loudspeaker, unless a row says otherwise.

| Test | Result |
|---|---|
| Recorded missions 1 to 9 and 11 with the program of the image | PASS, recorded step and random number. 1 to 5 on openSUSE Leap 15.6, the others on the development machine |
| Missions 1 to 5 once more with native pointer and wide aspect | PASS, recorded step and random number |
| `smoke-test.sh`: Leap 15.6 with the USA disc, Ubuntu 24.04 with the European disc and as an upgrade of 0.2.0 | PASS: import, first mission, save, second start |
| `smoke-test.sh --incomplete` with the RIP version | PASS: menu reached |
| Selection rectangle with a real mouse in a private window, OpenGL in software, 1704x960 → `9129812` | PASS: about 113 pictures per second at 12 steps; people inside are selected; behind the panels; its start moves with the scrolling map |
| Menu, film and loading picture at 2560x1440, clicks with a real mouse at 1704x960, the same way → `9129812` | PASS: 640x480 fills the height, clicks arrive on the intended pixel |
| Classic pointer and 4:3 picture, the same way → `9129812` | PASS: the game draws its own rectangle |
| Rectangle and enlarged menus with Vulkan, or on a graphics card | UNVERIFIED: no Vulkan driver in software on this computer |
| Contents compared with the original media, sources of bundled libraries | PASS |
| GitHub workflows on `9062ee0`: GCC, Clang, sanitizers, scripts, AppImage | PASS |
| Downloaded again and compared with the tested file | PASS, identical |

## Release 0.2.0, 2026-12-26

On the published AppImage, built in the container from the tag `v0.2.0` (`a7848b2`), without a display or loudspeaker.

| Test | Result |
|---|---|
| Recorded missions 1 to 9 and 11 with the program of the image | PASS, recorded step and random number. 1 to 5 on openSUSE Leap 15.6, the others on the development machine |
| `smoke-test.sh`: Leap 15.6 with the USA disc, Ubuntu 24.04 with the European disc and as an upgrade of 0.1.0 | PASS: import, first mission, save, second start |
| `smoke-test.sh --incomplete` with the RIP version | PASS: imported without programs, clear message, menu reached |
| Edge scrolling on and off at 1920x1080 | PASS: the view moves with it and stays without it |
| Contents compared with the original media, sources of bundled libraries | PASS |
| GitHub workflows on `a7848b2`: GCC, Clang, sanitizers, scripts, AppImage | PASS |
| Downloaded again and compared with the tested file | PASS, identical |
| A visible desktop, real sound, another graphics card | UNVERIFIED |

## Native port, 2026-12-26

On the source code of the commit that added this section, headless. The game folder was a fresh import of the USA disc without any program file,
the build a normal one without `src/compare`; the original side ran in a developer build.

| Test | Result |
|---|---|
| Recorded missions 1 to 9 and 11 | PASS, all end at the recorded step with the recorded random number |
| Import of the USA and the European disc | PASS, no `.exe` or `.dll` in the result; mission 1 won with both |
| Test suite without the renderer tests, developer build, GCC | 577 PASS, 1 SKIPPED (Turkish locale not installed), of 578 |
| Missions beside the original, every rewritten function | PASS, 0 differences. Missions 9 and 11 on this commit; 1 to 4 and 8 just before the last two small corrections; 5 to 7 earlier the same day |
| `menu_check.sh`, `save_check.sh` | PASS: 9 equal pictures; equal saves, each side loads the save of the other |
| `lan_check.sh` with native, original and comparison on both sides | PASS, 12 of 12 |
| Menus at 1280x800, 1920x1080 and 3440x1440 beside the original | PASS, equal pixel by pixel. In the mission only water, fountain and walking people differ |
| Undefined behaviour sanitizer, missions 1, 2, 5, 11 | PASS after two corrections; mission 11 was repeated with them |
| Address sanitizer, mission 1 | PASS after the correction of a crash on the page of a victory. The heap of the game is our own, so errors inside of it are not seen |
| Build with Clang, warnings as errors | PASS |
| AppImage from the container (GCC 14), openSUSE Leap 15.6 without desktop | PASS: import, first mission, save, second start, missions 1 to 5 won as recorded. On `cd3ae1e` |
| The same image in Ubuntu 24.04 | PASS with the European disc; PASS as an upgrade of 0.1.0 with its installation and save |
| Mission 1 in a private window at 1920x1080, Vulkan and OpenGL, 800x600 picture | PASS, recorded step and random number. No loudspeaker |
| A visible desktop, real sound, another graphics card | UNVERIFIED |
| Processor time of mission 1 | 7 and 15 s in two runs; release 0.1.0 needs 38 and 39 s |

## Release 0.1.0

All on the source code of the tag `v0.1.0`, 2026-12-25, headless, with the rewritten functions in use:

| Test | Result |
|---|---|
| Recorded missions 1 to 9 and 11 | PASS, all end at the recorded step with the recorded random number |
| Test suite without the renderer tests, GCC | 555 PASS, 1 SKIPPED (Turkish locale not installed), of 556 |
| Mission 1, every rewritten function beside the original | PASS, 0 of 2,390 compared functions differ |
| `save_check.sh`, `menu_check.sh`, `lan_check.sh` | PASS: equal saves, 9 equal pictures, 9 network runs |
| Menus at 1280x800, 1920x1080 and 3440x1440 beside the original functions | PASS, equal pixel by pixel; missions differ only by water and moving figures |
| Mission 9 in comparison mode | **FAIL**: one order to a group differs. Played normally it ends as recorded. Corrected on 2026-12-26 |
| A real window, a real sound device, another graphics card | UNVERIFIED for this release |

## Builds and automated tests

| Test | Result | Commit | Evidence |
|---|---|---|---|
| Build with GCC 16.2, all targets, warnings as errors | PASS, from a copy of the working tree, not a clean checkout | → `ecaa750` | `lead/evidence/vol.txt` |
| Build with Clang, all targets, warnings as errors | PASS; not repeated on later commits | → `8440798` | `report-Packaging.md` |
| Test suite without the renderer tests, with game, discs and saves, GCC | 176 PASS, 1 SKIPPED (Turkish locale not installed), of 177 | → `b6ff54b` | `lead/evidence/ctest-full.txt` |
| Complete test suite with Clang | UNVERIFIED: an earlier tree passed, but two test programs were missing from it | → `90f6b1a` | `report-Packaging.md` |
| Test suite without the renderer tests, address and undefined behaviour sanitizers | PASS: 143 each, 3 of them SKIPPED | `3a84db5` | `report-Packaging-final.md` |
| Missions 1 to 3 played with both sanitizers | PASS: no report, same result as without. Leaks and data races are not covered | `3a84db5` | the same |
| Tests without game files | UNVERIFIED for the whole suite; single groups skipped as intended | | |
| Renderer tests (9 groups, private window) | **Not stable.** In order: 8 of 9 (OpenGL without persistent buffers ran into the time limit); 3 of 4 repeated ones (OpenGL on X11 failed its vsync test); 9 of 9; 7 of 9 (both X11 groups failed: Vulkan could not create a device, `VkResult -3`, and the X connection broke). Other programs occupied the graphics card and the processor | → `ecaa750` | `build/leadq/rend*.txt`, session log |
| Repository check | PASS | `90f4697` | `packaging/check_repository.py` |
| Content gate on package directory and image; planted originals | PASS on image `3a84db5`; all planted files refused in an earlier test | `3a84db5`; planted → `90f6b1a` | `report-Packaging-final.md` |
| GitHub workflows | First run on 2026-12-25: the GCC job with all its tests PASS; Clang, sanitizer, script and AppImage jobs failed because of the workflows and tests themselves and were corrected after the release | `v0.1.0` | GitHub Actions |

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
| Verification | PASS: a changed, a missing and an additional file are each named. The additional one is only a note | `8e28710` | `Research/logs` |
| Repair | PASS: both files restored, an extra file, saves and settings untouched | `90f4697` | the same |
| Reimport with `--replace` | PASS: player file, save and settings unchanged | `90f4697` | the same |
| Import wizard: USA ISO with cancel and added music, RIP, Europe, Europe completed from the USA disc | PASS, driven by a test program without a window | → `72216a5` | `report-Launcher.md` |
| Launcher starts the completed European copy | PASS: intro film seen, exit code 0; started with `--skip-launcher`, not with the button | → `72216a5` | the same |
| Launcher on a visible desktop: USA ZIP imported, game started | PASS: import complete, see the desktop session below | build not recorded | log files of the program |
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
| All 11 missions at 1064x600, map edges on all sides; mission 11 also up to 1704x960 and 2120x888 | PASS by looking at the pictures, headless | → `65801c4` | `report-Viewport2.md` |

## Missions

Details: [docs/campaign-compatibility.md](docs/campaign-compatibility.md).

| Mission | Starts | Goal page | Won | Lost | Saved and loaded | Commit |
|---|---|---|---|---|---|---|
| 1 | PASS | PASS | PASS, mission 2 opens and stays open after a restart | PASS, mission 2 stays closed | PASS | won `8e28710`; lost → `88c9220` |
| 2 | PASS | PASS | PASS, mission 3 opens and stays open after a restart | PASS, mission 3 stays closed | works, state only roughly compared | won `8e28710`; lost and saved → `88c9220` |
| 3 | PASS | PASS | PASS, mission 4 opens, loads and runs | PASS, mission 4 stays closed | UNVERIFIED | won `8e28710`; lost → `493ce4d` |
| 4 | PASS | PASS | PASS, mission 5 opens | UNVERIFIED | PASS: saved in the middle, loaded in a new process, won | → `e4f3117` |
| 5 | PASS | PASS | PASS, mission 6 opens | PASS | UNVERIFIED | → `32f6851` |
| 6 | PASS | PASS | PASS, mission 7 opens (6 of 6 runs) | UNVERIFIED | UNVERIFIED | program of `c5c3d46` |
| 7 | PASS | PASS | PASS, mission 8 opens (2 of 2 runs) | partly | UNVERIFIED | program of `c5c3d46` |
| 10 | PASS | PASS | not won | partly | UNVERIFIED | program of `c5c3d46` |
| 8 | PASS | PASS | PASS, mission 9 opens | PASS | UNVERIFIED | won `c5c3d46`; lost `e919200` |
| 9 | PASS | PASS | PASS, mission 10 opens | PASS | UNVERIFIED | `e919200` |
| 11 | PASS | PASS | PASS, end films and credits | PASS | UNVERIFIED | won `c5c3d46`; lost `e919200` |

"Starts" = about 20 seconds without orders, headless. Missions 4 to 11 were opened with a changed player file. That proves
loading, not that the campaign can be played through. Missions 1 to 5 were won one after the other by one player with ordinary orders. Missions 6 to 9 and 11
were won with ordinary orders too, but each from such a changed player file.

| Test | Result | Commit | Evidence |
|---|---|---|---|
| Scripts that win missions 1, 2 and 3 with ordinary orders | PASS: 21 of 21, 5 of 5 and 5 of 5 runs, each ending at the same step with the same random number | → `493ce4d` | [docs/campaign-compatibility.md](docs/campaign-compatibility.md) |
| The same as one campaign, `scripts/tests/campaign.sh` | PASS with default settings, and with native pointer and scenery repair: identical results, 4:3 picture | `8e28710`; second → `3a84db5` | `lead/evidence/camp.txt` |
| Missions 1 to 3 played to an end in the original, for comparison | UNVERIFIED | | |
| Mission 1 against the original, still pictures | 0.15 to 1.3 % different pixels; two runs of the original differ by 0.25 to 0.83 %. In three pictures examined closely only moving things differ | → `d2df2b3` | [docs/reference-baseline.md](docs/reference-baseline.md) |
| Start of mission 3 against the original | Same scenery in the visible part | → `d2df2b3` | the same |

## Saves

| Test | Result | Commit | Evidence |
|---|---|---|---|
| Mission 1: save, play on, load in the same and in a new process | PASS: step, things, money and men as saved | → `f750cde` | [docs/save-compatibility.md](docs/save-compatibility.md) |
| Saves of the original under Wine loaded here, and ours loaded there | PASS for loading, mission 1 only. Both programs show the same missing scenery | → `d2df2b3` | [docs/reference-baseline.md](docs/reference-baseline.md) |
| Optional repair of missing scenery, two faulty saves | PASS: roof and bench visible | → `d2df2b3` | `lead/evidence/scen.txt` |
| F3 in a mission | Looks for `save0.x13`, does not find it, the mission goes on | → `c14c6bf` | `lead/run/f3.log` |
| Player progress after victories and restarts, missions 1 to 3 | PASS | → `493ce4d` | [docs/campaign-compatibility.md](docs/campaign-compatibility.md) |
| Saves in fights and during events, missions 3 to 11, saves made on Windows | UNVERIFIED | | |

## Input, display, sound, films

| Test | Result | Commit | Evidence |
|---|---|---|---|
| Selection by click and box, order, order menu, minimap jump, leader key, Space, Esc, scrolling by key and edge | PASS in mission 1, headless, by looking at the pictures | → `4c5baa0` | [docs/input-analysis.md](docs/input-analysis.md) |
| Shift adds, Ctrl removes, Ctrl runs, Shift queues, Alt and digit joins | PASS after a repair: Shift and Ctrl had not worked before. Private window, compared with the memory of the game | → `65801c4` | `report-Viewport2.md` |
| Key for selecting all units | PASS after a repair: it was never sent before. Takes at least 8 units, the same ones as a box around them, in a private window | → `65801c4` | the same |
| Double click; comparison of the selected units with the original | UNVERIFIED | | |
| Click, drag and order in a mission at desktop scale 1.5, after two resizes, in full screen and back, picture 800x600 | PASS: 27 of 27 | → `65801c4` | the same |
| The same with a 1280x720 picture | UNVERIFIED: no complete run; two orders ended 43 pixels from the target | | the same |
| Full screen on and off twice, focus loss, confinement and stuck keys in menu, film and mission | PASS: 72 of 72 at scale 1.5, 74 of 74 at scale 1 | → `65801c4` | the same |
| Pointer drawn by the desktop, scales 1 and 1.5 | PASS: 5 of 5 each, up to 2 pixels off | → `65801c4` | the same |
| Controller through a simulated joystick | PASS with the native pointer: 16 of 16. With the original pointer one check, removing by the right shoulder button, is UNVERIFIED | → `65801c4` | the same |
| Real controller, Steam Deck | UNVERIFIED | | |
| Pointer position with real pointer events, desktop scale 1, 1.25 and 1.5 | PASS: 36 of 36 points each, **main menu only**, private window | → `c14c6bf` | `lead/run/ri-*.txt` |
| Mission 1 in a private window | PASS with OpenGL and with Vulkan (4:3) | OpenGL → `4b14241`, Vulkan → `d2df2b3` | `gl-play.png`, `ov.png` |
| Loss of the graphics device, simulated with a debugger, Vulkan and OpenGL | PASS: two forced failures, the third attempt worked, mission 1 went on | → `b6ff54b` | `lead/lostrun` |
| Real loss of the graphics device with this version | UNVERIFIED; see the window run below | | |
| Sizes up to 4K and 21:9 while playing, several monitors, real X11 session | UNVERIFIED | | |
| **First session on a visible desktop**, 2026-12-24 01:52: 2560x1440, Vulkan, sound through PipeWire; intro, briefing and mission film opened, mission 1 ran | PASS as far as the log goes: exit code 0 after 36 seconds. The log does not say who played, and nobody has reported how it looked or sounded | build not recorded | log files of the program |
| CD music against the disc | PASS for tracks 06 and 09: correlation 0.9999, level 100 %. Mixed output written to a file | → `88c9220` | [docs/audio-analysis.md](docs/audio-analysis.md) |
| Click at the start of sounds | Fixed; tests for the mixer | `88c9220` | `tests/audio` |
| Volume sliders of the game (total, CD music) | PASS for CD music: level follows the slider and is remembered after a restart | → `ecaa750` | `lead/evidence/vol.txt` |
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
| Two hours in a private window, mission 1, Vulkan | **FAIL**: ended after 65 minutes (00:44), when the graphics driver of the whole computer reset. The program could not start its graphics again and stopped. Recovery was added afterwards | → `10213bb` | `lead/evidence/long-window-samples.txt` |
| 1 hour 58 minutes without a window, mission 1, real time | PASS: ended by the script with code 0, no warning. Own memory 200 MiB after one minute, at most 247 MiB, 221 MiB at the end; 4 threads and 11 open files throughout. Load of one core rose from 6 to about 50 %, the speed stayed the same | → `3a84db5` | `lead/evidence/long-headless-samples.txt` |
| Processor time in long missions | Grows: a list in the original's own code gets longer. Reduced by 29 % over 16,600 steps, with the same simulation result | → `0d9e3ba` | [PERFORMANCE.md](PERFORMANCE.md) |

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
| Container build with bubblewrap from a clean commit | PASS | image `3a84db5` | `dist/` |
| Clean Ubuntu 24.04 without Wine: USA BIN/CUE import, verification, mission 1, save, restart, load | PASS without window, graphics card and sound device | image `3a84db5` | `report-Packaging-final.md` |
| Missions 1 to 3 won there with the image and the game it had imported | PASS: same steps and random numbers as on this computer | image `3a84db5` | the same |
| Upgrade: import and save with image `90f4697`, then play with `3a84db5` | PASS: no new import, player file and save unchanged | image `3a84db5` | the same |
| European CUE and RIP ZIP: data imported, start refused | PASS | image `3a84db5` | the same |
| Running game without Wine: process, open files, loaded libraries | PASS: no child process and no part of Wine | → `3a84db5` | `Research/no-wine.txt` |
| Recovery after a lost graphics device (`b6ff54b`) in an image | UNVERIFIED: newer than the image | | |
| The same on openSUSE Leap 15.6 with glibc 2.38, the oldest supported: start, import, save, load, missions 1 to 4 won | PASS | image `3a84db5` | [docs/packaging.md](docs/packaging.md) |
| Ubuntu 23.10: glibc 2.38, but the C++ runtime of GCC 13 | FAIL: does not start. GCC 14's runtime is now a stated requirement | image `3a84db5` | the same |
| podman, docker, other distributions, image in a window | UNVERIFIED | | |
