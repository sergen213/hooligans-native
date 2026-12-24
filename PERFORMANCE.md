# Performance

The speed of the game itself is a matter of correctness, not of performance: see [docs/timing-analysis.md](docs/timing-analysis.md).

## Rules

- State machine, build type, commit, window size, renderer, settings, duration and number of samples.
- Average = pictures divided by time. "1 % low" = 1000 divided by the mean of the slowest 1 % of picture times in ms. A queued
  picture is not a displayed picture.
- Keep three rates apart: steps of the simulation, pictures drawn by the game, pictures presented by the host.
- The presented rate says nothing about the speed of the game. Always report the simulation rate with it.
- A result from a run without a window is marked as such.

## Target values

| Item | Target | Origin |
|---|---|---|
| Simulation and drawing in a mission | one step and picture every 83 ms, 12 per second; 158 to 23 ms with the slider GAMESPEED | Measured in the original under Wine, [docs/reference-baseline.md](docs/reference-baseline.md) |
| Menus and films | one step every 41 ms, 24.4 per second | the same |
| Film files | 12 pictures per second | Header of the files |
| Waiting between steps | hardly any processor time | The original asks for the time without a pause (`XIIIGame.dll` 0x1000d4a0). `src/game/timing.cpp` sleeps instead |

## Results

**Preliminary.** Other programs kept the machine very busy (load 22 to 52 on 16 threads). Rates without a limit and the slowest pictures
are therefore worse than on a free machine and must not be compared between rows. The game's own rate and the processor time are usable.

Ryzen 7 5700X3D, GTX 1080 Ti (580.196.11), CachyOS, private KWin session, window 800x600, `RelWithDebInfo`, commit `10213bb`.
Command: `--benchmark` with `scripts/tests/benchmark-mission.txt`, 20 to 30 seconds each.

| Place | Renderer | Vsync | Presented per second | Median ms | 95 % ms | Pictures of the game per second | Load of one core |
|---|---|---|---:|---:|---:|---:|---:|
| Mission 1 | Vulkan | on | 60.0 | 16.7 | 17.6 | 12.0 | 6.5 % |
| Mission 1 | OpenGL | on | 55.7 | 16.7 | 19.2 | 12.0 | 8.0 % |
| Mission 1 | Vulkan | off, no limit | 2641 | 0.21 | 1.3 | 12.0 | 44 % |
| Mission 1 | OpenGL | off, no limit | 1930 | 0.33 | 1.6 | 12.0 | 66 % |

* The game keeps its 12 pictures per second whether the window shows 60 or 2600.
* In play the program needs less than a tenth of one core. The original keeps a whole core busy, because it waits in a loop.
* One earlier run with vsync at load 50 showed 39.9 pictures per second with pauses of 0.1 s. It did not recur at load 22 to 27.
* **Long missions cost more.** The game's computer opponent keeps adding goals to a list and searches all of it at every step
  (`Hooligans.exe` 0x47ee20). After an hour in mission 1 a step took about 50 of its 83 ms, at the start 2 to 3 ms. This is the original's code;
  the original itself was not measured for so long. The pointer check that this search calls most is now answered without leaving the
  game's code: 29 % less processor time over 16,600 steps, with the same simulation result.
* **A run in a window ended after 65 minutes** (2026-12-24, 00:44) when the graphics driver of the whole computer reset; the desktop session
  was lost as well. The program could not start its graphics again and stopped. Until then its own memory had stayed at 255 MB.
* Import of the USA BIN/CUE set: 2.9 s from one NVMe disk to the same disk.

**Second measurement, quieter machine** (load 14 to 20), AppImage `e919200`, vsync on, 30 seconds each, otherwise as above:

| Place | Renderer | Presented per second | 1 % low | Median ms | 99 % ms | Pictures of the game per second | Load of one core | Peak memory |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| Mission 1 | Vulkan | 60.1 | 53.5 | 16.7 | 18.2 | 12.0 | 5.8 % | 315 MiB |
| Mission 1 | OpenGL | 60.0 | 53.1 | 16.7 | 18.4 | 12.0 | 7.1 % | 453 MiB |
| Main menu | Vulkan | 60.1 | 48.8 | 16.7 | 18.3 | 24.4 | 2.3 % | 161 MiB |

## Measurements to make

| Item | Result |
|---|---|
| All results above on a free machine; displays of 144 and 240 Hz | unverified |
| Picture times in the menu and in a crowded mission | unverified |
| Processor time in the menu and in the background; the original on the same machine | unverified |
| Input to game, input to picture | unverified |
| Start to menu, loading time per mission | unverified |
| Memory, handles and threads over two hours | without a window: stable for 1 hour 58 minutes, see [TEST_RESULTS.md](TEST_RESULTS.md); in a window: 65 minutes, see above |
| Number of surfaces in a mission | unverified; expected to be thousands, see [docs/external-research.md](docs/external-research.md) |
