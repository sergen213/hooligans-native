# Reference baseline

How the original game (USA disc, `Hooligans.exe` SHA-256 `59688f445ef3…`) behaves under Wine 11.23, and how to repeat it.
Development reference only: the port does not use Wine. Pictures, logs and saves are in `.local/Reference` and are not tracked.

Machine: 16 threads, GeForce GTX 1080 Ti, Linux 7.4, 2026-12-23. The machine was busy with other work during all measurements
(load average 54 to 82), so times and processor load are rough. "Measured" and "seen" mean observed in a run, "code" means read
from the program. There was no run on Windows, so an effect of Wine cannot be ruled out where nothing else is said.

## 1. Running it

```
scripts/reference/run.sh setup                        # game folder and Wine prefix, from .local/extracted
scripts/reference/run.sh play menus mission1          # replays paths from scripts/reference/paths
scripts/reference/run.sh play measure --trace +fps    # adds Wine's count of screen updates
scripts/reference/run.sh repl                         # one JSON step per line, to find coordinates
scripts/path-to-script.py scripts/reference/paths/mission1.json > script.txt     # the same path for the native build
scripts/compare-shots.py .local/Reference/captures/mission1 NATIVE_DIR [--diff DIR]
```

* The game runs in a sandbox (bwrap) without a network and without the home directory, on a private screen, with a sound device
  that leads nowhere. Exit code 77 means that the session or a tool is missing.
* Every path starts like a first start: no profile, no saves. `HGN_REF_KEEP=1` keeps them.
* `HGN_REF_SCREEN=1024x768` with `--offset 112,84` runs the same menu clicks at another resolution.
* `HGN_REF_NAME=NAME` uses a second game folder and prefix, for two runs at the same time.
* The runner moves itself into its own control group. Beside builds in the same group, the busy loop of the game got only 7 to
  20 % of a core, and all times were wrong.

A path is `{"about": …, "files": {…}, "steps": [[verb, arguments…], …]}`; the verbs are the `do_*` methods of `hgnref.py`.
`files` puts profiles and saves into the game folder before the start. A `["native", LINE]` step is only for the native script.

| Path | Pictures |
|---|---|
| `boot` | company pages, first film, first page |
| `menus` | every page of the main menu |
| `mission1` | campaign page, briefing, film, loading, start, selection, order, camera, small map, mission menu, options, load, save |
| `saves`, `load` | mission 1 saved, then loaded in a new process |
| `mission3` | start of mission 3; needs a profile with the season open in `.local/Reference/saves/season` |
| `measure`, `speed` | the values in sections 4 and 5 |

`.local/Reference/captures/index.json` lists all pictures.

## 2. What happens at the start

Company pages, film `intro.m13`, main menu. Without a file `Profiles` the menu opens on the I.D. page, which has to be confirmed
once. A click on EXIT ends the program without a question.

* **Settings.** The game reads `XIIIHooligans.ini` from the Windows folder, not from its own (traced). When the file is missing
  there, it looks for films with the extension `.avi` and stays on a black screen (seen).
* **Films under Wine.** Wine starts a film 200 ms in the future, so its position is negative at first (traced). The game takes a
  negative position for the end (code, `XIIIGame.dll` 0x10002a0f) and closes the film at once: films are skipped or black. This is
  a fault of the combination with Wine, not of the codec. Wine decodes Indeo 5 through GStreamer.
  `hgnref.py` changes one byte of this test in the memory of the running program; all films then play. `--wine-films` leaves it alone.
* **Skipping films.** Escape ends a film. The briefing film is ended by a second click on RUMBLE. F8 ends the tutorial.
* **Services of Wine.** On a busy machine some of Wine's services held up the start by a minute. The runner disables them.

## 3. DirectDraw, traced

`IDirectDraw4`, exclusive full screen (cooperative level 0x11), `SetDisplayMode(800, 600, 16)`, a primary surface with a back
buffer. Every picture ends with one `Flip` with flags 0. Between two flips there are many small `Blt` calls, about 100 in mission 1,
and as many `IsLost` calls. The game draws its pointer into the picture.

## 4. Speed

The timer object of `XIIIGame.dll` (0x10047de4) keeps its period and the `timeGetTime` value of the last call. It was read every
0.5 ms, which shows every single call without stopping the program.

| Situation | Period | Calls per second | Changed pictures per second | Screen updates (Wine `+fps`, mean) |
|---|---:|---:|---:|---:|
| Films, main menu | 41 ms | 24.38 at 1024×768, 23.5 at 800×600 | 0 while nothing moves | 24.4, 22.7 |
| Mission 1, nothing ordered | 83 ms | 11.99 | 12.0 | 11.99 |
| Mission 1, squad walking | 83 ms | 11.78 | 11.7 | 11.80 |
| Mission 1, scrolling | 83 ms | 12.02 | 12.0 | 12.03 |
| Menu inside the mission | 41 ms | 24.36 | 0 | 24.36 |
| Mission 1 at 1024×768 | 83 ms | 11.4 to 11.9 | 11.0 to 11.9 | 11.4 to 11.9 |

* **12 steps per second is the real default speed of a mission.** The median step was exactly 83 ms in every run. Single longer
  steps (up to 0.4 s) come from the busy machine; the game does not catch up after them.
* One call gives one step of the game and one picture. The resolution changes neither.
* While it waits, the game asks for the time without a pause: 99 % of one core on a machine with little other work (load
  average 8).
* The options page has a slider **GAMESPEED**. It changes the period of the same timer:

| Slider | Period | Calls per second |
|---|---:|---:|
| left end | 158 ms | 6.33 |
| default, near the middle | 83 ms | 12.0 |
| right end | 23 ms | 33.0 measured; 43 would be possible on a free machine |

## 5. Pointer, memory, loading

* From moving the pointer to the changed picture: 12 to 51 ms in the menu (median 32), 96 to 199 ms in a mission (median 157),
  10 tries each. The original samples the pointer once per step, so one step is the largest part of this.
* Resident memory with Wine: 370 MiB in the menu, 495 MiB in mission 1.
* From the end of the film to the running mission 1: 0.4 to 10 s, depending on the other work on the machine. Not a value to compare with.

## 6. Native build against the original

`compare-shots.py`, tolerance 0, pointer left out, 800×600. "Two runs of the original" is the scatter that chance alone causes.

| Picture | Native / original | Two runs of the original |
|---|---:|---:|
| Main menu, season, riot, load, options | 0 pixels | 0 pixels |
| Mission 1, start | 0.15 % | 0.25 % |
| Selection | 0.32 % | 0.26 % |
| Order | 0.77 % | 0.57 % |
| Mission menu, options, load, save | 1.3 % | 0.83 % |
| Small map | 1.3 % | 0.74 % |

In the mission pictures looked at in detail (start, small map, mission menu), only things that move differ: people, a vehicle, a
fountain, a turning object. Films and `camera-left` cannot be compared this way, because the moment of the picture differs.

### Missing scenery after loading

Each save was made and loaded in a new process, and the whole view was compared with the picture just before saving.

| Save made by | Situation | Loaded in the original | Loaded natively |
|---|---|---|---|
| original | no order, 1 | complete | not run |
| original | no order, 2 | part of the station roof missing | same fault |
| original | 4 s after an order, 1 | tree missing | same fault |
| original | 4 s after an order, 2 and 3 | tree missing | not run |
| original | 4 s after an order, first test | part of the roof missing | not run |
| native | no order | complete | complete |
| native | 4 s after an order, first case | part of the roof and a bench missing | same fault |
| native | 4 s after an order, second case | part of the roof missing | same fault |

So this is a fault of the original game. The cause is in [save-compatibility.md](save-compatibility.md), section 5. Mission 3 starts
with the same scenery in both programs: only people and the car differ in the visible part of the map.

## 7. Resolution

At 1024×768 the menu is centred. At 1600×1200 the original draws the menu picture for 640×480 in the upper left corner and fills
the rest with one colour (seen once).

## 8. Not reached

* Missions other than 1 and 3, the end of a mission, multiplayer, original saves of later missions.
* Sound and CD music: the runs have a sound device, but nobody listened, and there was no CD.
* Loading times, processor and graphics load on a free machine.
* The EU edition: its program is protected and was not run.
* Any run on Windows.
