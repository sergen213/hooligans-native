# Changes

## Unreleased

- Houses, vehicles and people cast shadows, in the direction of those that the original painted under trees and lamps. New switch in the launcher
  under Display; on in Enhanced and for everyone who already uses the hardware pointer, off in Classic.
- When the tutorial of the first mission refuses an order, the game adds that F8 ends it. On and off as above; the switch is under Gameplay.

## 0.2.2 – 2026-12-26

- Smooth scrolling: the city moves with every picture of the screen instead of 12 times per second, at the same speed. New switch in the launcher
  under Input; on in Enhanced and for everyone who already uses the hardware pointer, off in Classic.

## 0.2.1 – 2026-12-26

- With the hardware pointer, the selection rectangle follows the mouse at the rate of the screen instead of 12 times per second.
- With the wide aspect ratio, menus, films and loading pictures fill the height of the window.

## 0.2.0 – 2026-12-26

- **The game is a native port now.** All of its code is C++ in this repository; nothing of the original program runs any more. No `.exe` or `.dll` is
  needed or installed, and the kernel does not need `modify_ldt`.
- A mission needs less than half of the processor time of 0.1.0 (measured with mission 1, without a window).
- Fixed: a crash of the original when you leave the page of a victory or defeat right after it appears.
- The European disc and the data of the RIP version can be played. Some words are ours there, because only the USA program can be read.
- Imports no longer contain program files. Older ones stay valid; "Repair" adds the texts from the program once.

## 0.1.0 – 2026-12-25

First release. The project started on 2026-12-23 from the source code of
[pizza2-native](https://github.com/sergen213/pizza2-native) (commit `a1599af`). What was tested is in [TEST_RESULTS.md](TEST_RESULTS.md).

- Runs the program of the USA disc without Wine: menus, films, missions, saves, CD music from imported tracks, network games.
- Import from BIN/CUE, ISO, ZIP, 7z, RAR, disc folders and installed copies; verification, repair, and completion from a second original.
- Launcher in English, German and Turkish with import wizard, settings, saves and diagnostics.
- Vulkan and OpenGL. The city can fill wide windows; menus stay centred.
- Pointer drawn by the desktop, adjustable scrolling, and an option to skip logos and intro film.
- Saves are written completely or not at all, and the previous version is kept.
- Option to show scenery that the original loses after loading a game. On in Enhanced, off in Classic.
- The game's own sliders for total volume and CD music work and are remembered.
- Fixed: a short click at the start of sounds when the effects volume was lowered.
- Fixed: empty menus with an installed copy that has no `XIIIHooligans.ini`.
- The game speed slider works as in the original.
- Controllers: the right stick moves the pointer, the left stick scrolls the map. Tested with a simulated controller only.
- If the graphics driver fails, the game pauses and tries to continue, instead of closing.
- Checking the installation also lists files that do not belong to the game. Your own badges and levels are fine.
- When only the European or a RIP copy is imported, the message says why it cannot start and what is missing.
- Long missions need less processor time. They still need more the longer they last, which comes from the original.
- Fixed: a crash of the original when you click an arrow in a shop and then quickly select something else.
- Fixed: a crash of the original in longer missions, caused by the computer opponent using memory it had already given back.
- The game is now being rewritten in C++ so that it will one day run without the original program. The first functions are in use; see `docs/port-status.md`.
- Network games: `XIIIConnection.dll` is no longer needed. Our own code takes its place and still plays with the original.
- Fixed: a crash of the original in mission 6 when a figure with an empty picture is drawn see-through.
- `XIIIGame.dll` is no longer needed: pictures, sound, films, files, pointer and the main loop are our own code now.
- The rules of the game (men, fights, ways, police, shops) run completely as rewritten C++.
- The computer opponents, the menus and most of what a mission shows run as rewritten C++ too.
- Network games check every message of the other players.
- Fixed: the option to switch off scrolling at the screen edge had stopped working with the rewritten functions.
- Fixed: orange instead of white texts on the menu buttons, a fault since the first rewritten functions. The buttons of the original can miss
  a new background when it takes the place of the old one in memory; now they always notice it.
- Fixed: a crash of the original, seen in mission 7, when the computer opponent wants to hand out vehicles and buildings and none is free.
- Fixed: Shift and Ctrl with the mouse now add, remove, queue and run. The key left of 1 selects all units.
- Fixed: Alt+Tab and Alt+Enter no longer end a film.
- Fixed: the map no longer keeps scrolling after you leave the window.
- AppImage from a container build. A newer one keeps your imported game and saves.
