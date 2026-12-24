# Test results

PASS, FAIL, SKIPPED, BLOCKED or UNVERIFIED. A test that did not run is never PASS. Each result names the commit; while there is
none, it names date and build. Add the command or script and where the evidence is kept (`.local/`, not tracked).

Machine unless a row says otherwise: Ryzen 7 5700X3D, NVIDIA GTX 1080 Ti (580.196.11), CachyOS, Linux 7.4.0-2.

## Builds and automated tests

| Test | Result | Commit or build | Evidence |
|---|---|---|---|
| Build with GCC, all targets | UNVERIFIED | | |
| Build with Clang | UNVERIFIED | | |
| Unit tests without game files | UNVERIFIED | | |
| Unit tests with game files | UNVERIFIED | | |
| Repository check and content gate | UNVERIFIED | | |
| Container build and AppImage | UNVERIFIED | | |
| GitHub workflows | UNVERIFIED | | |

## Import

| Test | Result | Commit or build | Evidence |
|---|---|---|---|
| USA BIN/CUE, command line | UNVERIFIED | | |
| USA ISO | UNVERIFIED | | |
| European BIN/CUE | UNVERIFIED | | |
| Installed copy, disc folder, archive | UNVERIFIED | | |
| Cancel, damaged image, full disk | UNVERIFIED | | |
| Validation, repair, reimport | UNVERIFIED | | |
| Import wizard | UNVERIFIED | | |

## Start and menus

| Test | Result | Commit or build | Evidence |
|---|---|---|---|
| USA edition: logo, intro film, main menu at 800x600, clean exit | PASS, without a window and with a dummy sound device; no comparison with the original | 2026-12-23, uncommitted working tree | Three pictures saved by a script; 542 pictures drawn, exit code 0 |
| The same in a window, Vulkan and OpenGL | UNVERIFIED | | |
| Every menu page and control | UNVERIFIED | | |
| Pixel comparison with the reference | UNVERIFIED | | |

## Missions

| Mission | Starts | Objectives | Won | Lost | Saved and loaded | Commit |
|---|---|---|---|---|---|---|
| 1 to 11 | UNVERIFIED | UNVERIFIED | UNVERIFIED | UNVERIFIED | UNVERIFIED | |

## Input, display, sound, films

| Test | Result | Commit or build | Evidence |
|---|---|---|---|
| Selection, orders, scrolling, minimap | UNVERIFIED | | |
| Resizing, full screen, focus loss, desktop scales | UNVERIFIED | | |
| Sound effects and CD music on a real device | UNVERIFIED | | |
| All films to the end, skipping | UNVERIFIED | | |

## Timing and long runs

| Test | Result | Commit or build | Evidence |
|---|---|---|---|
| Steps per minute against the original | UNVERIFIED | | |
| Same speed at different refresh rates | UNVERIFIED | | |
| Session of two hours | UNVERIFIED | | |

## Multiplayer

| Test | Result | Commit or build | Evidence |
|---|---|---|---|
| Two instances on one machine | UNVERIFIED | | |
| Two machines | UNVERIFIED | | |
| Host with the original on Windows | UNVERIFIED | | |
