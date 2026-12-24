# Known issues

## Not verified

- **Sound.** Nobody has listened to it. Two music tracks were compared with the disc by computer; effects, speech and distance were not.
- **Campaign.** Only mission 1 was won. Attempts at mission 2 have been lost so far. Missions 3 to 11 load and run, but were not played.
- **Saves** outside missions 1 and 2, in the middle of fights, and saves made on Windows.
- **Multiplayer** on a real network, between two computers, with more than two players, in three of the four kinds of game, and
  against the original.
- **Hardware.** Only one computer with an NVIDIA card was used. AMD, Intel, Steam Deck, controllers and CD-ROM drives are untested.
- **Display.** Resizing, full screen, focus loss and several monitors. Fractional desktop scales were checked in the menu only. The
  game has run in private sessions, never on a visible desktop.
- **Long sessions**, and comparison with real Windows. The reference was the original under Wine 11.23.
- **Packages.** The tested AppImage is older than the newest changes. The GitHub workflows have never run.

## Faults of this project

- The renderer tests are not stable on a busy computer. The X11 ones failed when other programs occupied the graphics card.
- `--verify-installation` names changed and missing files, but not additional ones.
- Doppler effect, sound cones and EAX are not implemented.
- With the native pointer, the selection box and the amount of money beside the pointer still move only once per step.
- On 32:9 screens the picture is at most 2120 pixels wide, because the smallest map is not larger. Above 596 lines there are bars at
  the sides.
- The scripted victory in mission 1 failed in one of four runs, probably because an order came late on the busy computer. Not traced.

## Limits that will stay

- Only x86-64 Linux, with a kernel that allows `modify_ldt`.
- Only the program of the USA disc runs. The European one is protected with SafeDisc, which this project does not remove. Its data can be
  used together with the USA program.
- Patched programs (RIP, NoCD) are refused.
- An ISO image contains no CD music. MDS/MDF and CCD/IMG images give data but no music. Use the BIN/CUE set.
- Track 08 of the USA disc image is silent. The European one has sound.

## Behaviour of the original

Not faults of this project. Seen in the original under Wine or read in its code.

- A mission runs at 12 steps and 12 pictures per second. The slider GAMESPEED changes both together.
- **Scenery can be missing after loading a game**, such as a piece of roof or a bench. Each piece of scenery starts a short idle action at
  random; if the game is saved during it, the piece is invisible after loading until it leaves the view and returns. Missions 3 and 8 can
  start with such gaps. The option to repair this is on in Enhanced and off in Classic. It was not tested in network games or in long play.
- **A guest who closes the window or loses the connection stops a network game for ever.** The others can only leave. Leaving with Escape works.
- F3 looks for a save named `save0.x13` and would load it without asking. The game never creates that name, so nothing happens.
- After a player is deleted, saves of the following players can appear under the wrong name (read in the code, not tried).
- Progress is written when the statistics page is left. Ending the program on that page loses the victory.
- A loaded mission does not repeat the same chance events as before.

Other faults that players report on Windows are in [docs/external-research.md](docs/external-research.md).
