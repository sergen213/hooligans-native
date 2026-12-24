# Performance

**Nothing has been measured yet.** This file sets the rules and the list of measurements.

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
| Simulation and drawing by the game | 12 steps per second | `Hooligans.exe` 0x451150 creates its timer with 12 per 1000 ms. Read in the code; measurement of the original pending |
| Films | 12 pictures per second | Header of the film files |
| Waiting between steps | hardly any processor time | `XIIIGame.dll` 0x1000d4a0 polls the clock in a loop without a pause, which would keep one core busy |

## Measurements to make

| Item | Result |
|---|---|
| Steps per second, original and host | unverified |
| Presentation at 60 and 144 Hz and without a limit, Vulkan and OpenGL | unverified |
| Picture times in the menu and in a crowded mission | unverified |
| Processor time in the menu, in a mission, in the background | unverified |
| Input to game, input to picture | unverified |
| Start to menu, loading time per mission | unverified |
| Memory, handles and threads over two hours | unverified |
| Number of surfaces in a mission | unverified; expected to be thousands, see [docs/external-research.md](docs/external-research.md) |
| Import time for the BIN/CUE set | unverified |
