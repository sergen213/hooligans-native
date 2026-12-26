# Roadmap

## Milestones

From section 32 of `goal.md`. **done** = every point has a result; **partly** = works in part, the next proof is missing; **open** = hardly
begun.

| Milestone | State | Next proof |
|---|---|---|
| M0 Project discovery | done | – |
| M1 Original installation | done | – |
| M2 Permanent media import | partly | Wizard by mouse from choosing the disc to the running game; a CD-ROM drive |
| M3 Native platform foundation | partly | Clean checkout built and tested with GCC and Clang |
| M4 DirectDraw compatibility | partly | Pixel comparison in more missions than the first |
| M5 Modern rendering | partly | Stable renderer tests; large and very wide windows; the same pictures through Vulkan and OpenGL in the game |
| M6 Input and camera | partly | Selection sets and scroll speed compared with the original; orders in a 1280x720 picture; a real controller |
| M7 Interactive gameplay | partly | More missions won with ordinary orders |
| M8 Simulation and performance | partly | Same speed at different refresh rates; two hours without a break; measurements on a free machine |
| M9 Audio and multimedia | partly | Somebody listens; all tracks; every film to its end |
| M10 Save game compatibility | partly | Saves in the other missions and in fights |
| M11 Campaign validation | stopped | Ended by the owner on 2026-12-24 in favour of the rewrite. Missions 1 to 9 and 11 were won; mission 10 and one player from the first to the last were not |
| M12 Multiplayer | partly | Two computers; the other three kinds of game |
| M13 Modernisation | partly | Wide Enhanced picture in the campaign test; a real controller |
| M14 Portability and optimisation | open | X11, AMD and Intel graphics, Steam Deck |
| M15 Release preparation | partly | Image in a window on another distribution, first run of the GitHub workflows |

## Definition of done

Section 35 of `goal.md`. A box is ticked only when the evidence exists, is recorded in [TEST_RESULTS.md](TEST_RESULTS.md) with a
commit. For runs before their commit, the nearest later commit is named and marked with an arrow. Everything else is **unverified** or
incomplete; what exists already is in the test results. Ticked: 14 of 50.

"Reference" means the original program of the same edition, observed in the isolated reference environment.

### Build and import

| | Point | Evidence needed |
|---|---|---|
| [ ] | Native Linux executable builds | `scripts/build.sh` from a clean checkout with GCC and with Clang, test summary |
| [x] | Runs without Wine or Proton | Process list and open files of a running game show no Wine part; run on a system without Wine |
| [ ] | Permanent graphical importer works | Wizard run from choosing the disc to the running game, with screenshots |
| [x] | ISO import | Import of the ISO made from the USA disc; all files equal to the manifest; note about missing music |
| [x] | BIN/CUE import | Import of the USA and the European set; nine music tracks with the right length |
| [x] | Import of an existing installation | Import from a copied game folder, including one with other letter case |
| [x] | Game data is validated | A changed, a missing and an additional file are each reported by name |
| [x] | Game files stay outside | `packaging/check_repository.py` and the content gate pass on repository and image |
| [ ] | Import is remembered | Second start of the launcher offers "Play" without a question |
| [x] | Reimport keeps saves and settings | Hashes of saves and settings before and after are equal |
| [x] | Repair works | Damaged and deleted files are restored, everything else is untouched |

### Picture and performance

| | Point | Evidence needed |
|---|---|---|
| [ ] | No black screen | Pictures of the start, menu and first mission in a real window on Vulkan and OpenGL, after switching full screen and focus |
| [ ] | No severe slowness | Frame times in the menu and in a crowded mission, with the measuring rules of [PERFORMANCE.md](PERFORMANCE.md) |
| [ ] | Isometric rendering is correct | Pixel comparison with the reference for at least one place per mission map |
| [ ] | Sprite position and drawing order | The same comparison with units in front of, behind and inside objects |
| [ ] | Vulkan works | Full test run with validation layers and no errors |
| [ ] | OpenGL fallback works | Same pictures as Vulkan; automatic change when Vulkan is missing |
| [ ] | Window resizing | Sizes from 640x480 to 4K and 21:9 while playing; pointer hits the same guest pixel |
| [x] | Full screen changes | Repeated changes and focus loss in menu, film and mission |
| [ ] | High-DPI mapping | Pointer test at desktop scales 1, 1.25, 1.5 and 2 |

### Controls and play

| | Point | Evidence needed |
|---|---|---|
| [ ] | Main menu fully usable | Script opens every page and uses each control, including profile creation |
| [x] | Missions start | Each of the 11 missions reaches its playable state |
| [ ] | Unit selection | Clicks at the edge of a sprite pick the same unit as the reference |
| [ ] | Group selection | Box, Shift, Ctrl, double click, number keys and `~` give the same sets as the reference |
| [ ] | Movement orders | Move, run, queued orders and default actions change the simulation as in the reference |
| [ ] | Camera scrolling | Speed and limits at each edge and key, compared with the reference |
| [ ] | Minimap | Left click moves the view and right click sends units to the same place |
| [ ] | Mouse response | Measured time from event to game, and from event to picture |
| [ ] | Keyboard | Every key named in the manual; text entry for profile, save name and chat |

### Simulation

| | Point | Evidence needed |
|---|---|---|
| [x] | Original simulation is preserved | Ten missions end at the recorded step with the recorded random number; function by function comparison ([docs/port-status.md](docs/port-status.md)) |
| [ ] | High refresh rates keep the game speed | Steps per minute at 30, 60, 144 and unlimited pictures per second |
| [ ] | Unit speed | Time for a fixed route of each unit type, equal to the reference |
| [ ] | Animation timing | Length of selected animations, equal to the reference |
| [ ] | AI behaviour | Same situations several times in host and reference; differences explained by random numbers |
| [x] | Objectives progress | Won and lost mission with the right follow-up |
| [ ] | Every mission tested | Table with start, objectives, win and loss for all 11 |
| [ ] | Campaign progress | A profile played from the first to the last mission; the map unlocks as in the reference |
| [ ] | Long sessions are stable | At least two hours, with memory, handle and thread counts over time |

### Sound, films, saves, network

| | Point | Evidence needed |
|---|---|---|
| [ ] | Sound and its timing | Recording from a private audio device compared with the reference; all nine tracks |
| [ ] | Films | Every film to its end with sound in step, skipped by click and by Esc |
| [ ] | Original saves can be loaded | Saves made by the reference load and continue |
| [ ] | Saving and loading | Repeated save and load in each mission; comparison of the state. See the building fault in [KNOWN_ISSUES.md](KNOWN_ISSUES.md) |
| [ ] | Multiplayer state is known | Two instances in all four kinds of game, or a documented reason why not |

### Product

| | Point | Evidence needed |
|---|---|---|
| [ ] | Classic and Enhanced profiles | Both give the same simulation results; Classic equals the reference picture |
| [ ] | Automatic regression tests pass | Complete list of passed, failed and skipped tests |
| [ ] | Known limits are documented | [KNOWN_ISSUES.md](KNOWN_ISSUES.md) reviewed for the release |
| [x] | AppImage on a clean system | Start in a fresh container or virtual machine with glibc of the stated minimum |
| [x] | Bundled importer needs no tools | Import inside that system from the BIN/CUE set |
| [x] | Upgrades keep the import | Older image imports, newer image plays the same installation |
| [ ] | No game files in the distribution | Content gate on the final image and source archive |
