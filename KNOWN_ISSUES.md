# Known issues

## State of the project

Early development. The original program reaches the main menu in a run without a window. Everything after that is
**unverified**: missions, input in a mission, saves, sound on a real device, multiplayer, windows and full screen, the launcher,
the AppImage. See [docs/compatibility-matrix.md](docs/compatibility-matrix.md).

## Limits that will stay

- Only x86-64 Linux. The original 32-bit code needs a processor that can run it and a kernel with `modify_ldt`.
- The executable of the European disc is protected with SafeDisc. This project does not remove or bypass that.
- Patched executables (RIP, NoCD) are refused.
- An ISO image contains no CD music. Import the BIN/CUE set for it.

## Limits of the original

Read in the program or its manual; not faults of this project.

- The game draws 12 pictures per second. The code says so; a measurement of the original is still missing.
- 16-bit colours, and one of eight fixed sizes from 640x480 to 1600x1200.
- Films have 12 pictures per second.

## Faults that players report for the original

Not reproduced by us. Compare with the original before treating them as our own faults. Sources:
[docs/external-research.md](docs/external-research.md).

- Some buildings are missing after a saved game is loaded, mostly on the Italian map.
- Switching away with Alt+Tab does not work well.
- The pointer feels sticky. It fits the 12 pictures per second.
- The first film crashes the game on Windows systems without the Indeo 5 codec. The host does not depend on that codec.
