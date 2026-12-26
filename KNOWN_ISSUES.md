# Known issues

## Not verified

- **Sound and look on a real desktop.** The owner played on one desktop and reported that it runs well. Nobody has reported how it sounded. Two music
  tracks were compared with the disc by computer; effects, speech and distance were not.
- **Campaign.** Missions 1 to 9 and 11 were won in tests, not all by the same player. Mission 10 loads and runs, but was not completed. Save often.
- **Saves** outside missions 1 and 2, in the middle of fights, and saves made on Windows.
- **Play network games only with people you trust.** The original believed everything that another player's program sends. Ours checks every message
  and drops what no original game sends, but a manipulated program can still cheat, stop the match, or find a hole that we did not.
- **Multiplayer** on a real network, between two computers, with more than two players, in three of the four kinds of game, and
  against the original.
- **Smooth scrolling, the selection rectangle of the window and the enlarged menus with Vulkan.** They are new in 0.2.1 and 0.2.2 and were only seen
  with OpenGL in software. Smooth scrolling was measured at 60 pictures per second, not on faster screens.
- **Hardware.** Only one computer with an NVIDIA card was used. AMD, Intel, Steam Deck, real controllers and CD-ROM drives are untested.
- **Display.** Several monitors, a real X11 session, and very large windows.
- **Two hours without a break in a window.** Without a window, 1 hour 58 minutes were stable. See the next section.
- Comparison with real Windows. The reference was the original under Wine 11.23.

## Faults of this project

- **The C++ code of the game is new.** It was written from 2026-12-24 to 26. All ten recorded missions end exactly as with the original, but other
  ways to play reach code that no test has seen. Please report what looks wrong; a developer build can compare it with the original
  ([docs/port-status.md](docs/port-status.md)).
- **A two-hour test in a window failed after 65 minutes**, when the graphics driver of the whole computer reset. The game now pauses and
  tries for a minute to start its graphics again, also with the other renderer. This was tested with a simulated loss only.
- **Long missions get slower.** After an hour in mission 1 one step took about 50 of the 83 ms it has. The cause is a growing list, which
  the original has too. The C++ version needs much less time for a step, but nobody has repeated the measurement of an hour with it.
- The renderer tests are not stable on a busy computer. The X11 ones failed when other programs occupied the graphics card.
- In a 1280x720 picture two test orders ended slightly beside the target. Not explained yet.
- Controller buttons can only be changed through SDL's own mapping. There is no radial menu.
- Doppler effect, sound cones and EAX are not implemented.
- Houses and cars that are painted on the ground, such as the station of mission 1, cast no shadow.
- With the native pointer, the amount of money beside the pointer still moves only once per step.
- People and cars still move only once per step, also while the city scrolls smoothly.
- The game's picture gets its size when the program starts. A window that is resized later scales it and may show bars until the next start.
- On 32:9 screens the picture is at most 2120 pixels wide, because the smallest map is not larger. Above 596 lines there are bars at
  the sides.

## Limits that will stay

- Only x86-64 Linux.
- Only the texts of the USA program can be read. Other editions show some words of ours instead of names of teams, labels and credits, and have
  no cheats. The European program is protected with SafeDisc, which this project does not touch.
- An ISO image contains no CD music. MDS/MDF and CCD/IMG images give data but no music. Use the BIN/CUE set.
- Track 08 of the USA disc image is silent. The European one has sound.

## Behaviour of the original

Not faults of this project. Seen in the original under Wine or read in its code.

- A mission runs at 12 steps per second, with one picture each. The slider GAMESPEED changes both together.
- **Scenery can be missing after loading a game**, such as a piece of roof or a bench. Each piece of scenery starts a short idle action at
  random; if the game is saved during it, the piece is invisible after loading until it leaves the view and returns. Missions 3 and 8 can
  start with such gaps. The option to repair this is on in Enhanced and off in Classic. It was not tested in network games.
- **A guest who closes the window or loses the connection stops a network game for ever.** The others can only leave. Leaving with Escape works.
- F3 looks for a save named `save0.x13` and would load it without asking. The game never creates that name, so nothing happens.
- After a player is deleted, saves of the following players can appear under the wrong name (read in the code, not tried).
- Progress is written when the statistics page is left. Ending the program on that page loses the victory.
- A loaded mission does not repeat the same chance events as before.

Other faults that players report on Windows are in [docs/external-research.md](docs/external-research.md).
