# Input

How the original turns mouse and keys into actions. Same conventions as in [rendering-analysis.md](rendering-analysis.md).

## From Windows to the game

- `HandleMessages` (engine 0x1000d340) pumps the queue once per timer step, 12 times per second. A click takes effect up to 83 ms later; that is the original.
- The window procedure keeps the pointer position from `WM_MOUSEMOVE` (engine 0x10047d98/9c, 16 bits each) and never asks Windows for it in full screen. Only windowed mode calls `GetCursorPos`. `SetCursorPosition` exists in the engine (0x10014fa0), but the program does not import it: the game never moves the pointer.
- A region is a rectangle of a control. A pointer move (engine 0x10003770) first reports *leave* and *enter* for every region it left or entered, whatever lies on top, then *move* from the top region down until one handles it.
- Buttons (engine 0x100033f0 down, 0x10003580 up) go from the top down in the same way. A click needs press and release in the same region. It is a double click when the press before was made with the same button at most 500 ms before this release. `WM_LBUTTONDBLCLK` is ignored, and the window class does not ask for it.
- Flags of an event: 1 left, 2 right, 4 Shift, 8 Ctrl, 0x10 middle, 0x20 Alt, 0x40 Windows key.
- The mouse wheel has no handler.

## Mouse in a mission

| Action | Effect | Code (exe) |
|---|---|---|
| Left click on a unit | Selects it; Shift adds, Ctrl removes | 0x408450 |
| Double click on a unit | Selects its group | 0x408450, `GenerateGroupSelectionOrder` |
| Left drag | Rectangle with a one pixel frame. Selects every own unit whose rectangle touches it; Shift adds, Ctrl removes. Both sides must be longer than 3 pixels | 0x46c7b0, 0x46c8a0, 0x444320, 0x409340 |
| Left click on a building or a foreign unit | Shows it in the info box | 0x408450 |
| Right click | Default command for the target, or move. Ctrl runs, Shift appends to the orders | 0x4082c0, 0x409570 |
| Right button held | Command menu around the pointer after 3 steps; release over an icon chooses it | 0x409e80 |
| Left click on the mini map | Centres the view there | 0x40afa0 |
| Right click on the mini map | Moves the selection there | 0x40afa0 |

World position = pointer + view offset (+0x60, +0x64 of the tile layer at exe 0x5460bc). A ground cell is 20x10 pixels.

## Keys in a mission

Exe 0x408cf0; the table is at 0x409288.

| Key | Effect |
|---|---|
| Arrow keys | Scroll while held |
| 1 to 9 | Select leader and group; Shift adds, Ctrl removes, Alt puts the selected units into the group. Pressed again while the leader is selected it centres the view |
| Key left of 1 (`VK_OEM_3`) | Select all units |
| Space | Hide or show the panels |
| Esc | In-game menu |
| T | Chat, multiplayer only |
| F8 | Ends the tutorial |
| F3 | Looks for `save\save0.x13` and would load it without asking. The game never writes that name, so nothing happens (tested) |
| F2 | Only builds the name of that file and does nothing with it |
| Shift+0 | Debug boxes of the depth order |
| Ctrl+letters | Typed cheats, single player only |

`VK_OEM_3` and the digits depend on the keyboard layout; the host sends them by key position. A low-level keyboard hook (engine 0x10003ff0) tells the program about Alt+Tab, Alt+Esc, Ctrl+Esc and the Windows keys.

## Camera

- Four strips, 4 pixels wide, lie along the edges of the picture (class `HGScroll`, created in exe 0x4428f0). *Enter* sets a direction bit in the level (exe 0x447310), *leave* clears it (exe 0x447330). Because enter and leave ignore what lies on top, the strips also work under the panels.
- Arrow keys set four other bits. Per timer step the view moves by twice the scroll speed of the player's profile in each direction that is set; key and edge together do not add up (exe 0x436e20). Then it is clamped to the map.
- Speed setting: profile field, read by exe 0x4298c0 through the level method at 0x409910. Seen at the default: 62 pixels per step, about 750 pixels per second, for keys and edges alike.
- The step belongs to the simulation timer, so the frame rate of the presentation cannot change the camera speed. The game speed slider does, as in the original.

`src/game/camera.cpp`: with edge scrolling off, *enter* does nothing; the keys still work. The speed in percent scales the value the level method returns; seen: 200 % moves 124 pixels per step.

A pointer that leaves the window while it is on a strip never sends *leave*. The host therefore posts one move away from the edge when the pointer leaves an unconfined window.

## Pointer

There are two pointers, both drawn into the picture once per step:

1. The engine's (`LoadCursor`, `SelectCursor`, `SetCursorOffset`, `EnableCursor`, engine 0x10014c90 to 0x10015010), used in the menus. `EndScreenUpdate` draws it last. Transparent colour: magenta.
2. In missions the engine's pointer is off and a sprite of the program follows the mouse (class `HGMouse`, object at exe 0x5451c8, step function 0x41ae60). It has one picture for the normal pointer and an animation of seven pictures each for two kinds of targets. A text beside it shows the money in a building.

`src/game/cursor.cpp` hands both to the desktop as pictures with their hot spot: it skips the engine's drawing (engine 0x1000dd1f) and sets the "do not draw" flag of the sprite (+0xb8). The text stays in the picture and still follows once per step, as does the selection rectangle.

## Tests

- `tests/app`: window to game and back for 14 window sizes, 8 picture sizes and desktop scales 100 to 200 %.
- `tests/game`: picture sizes, scroll scaling, pointer enlargement; with `HGN_GAME_DIR` also the changes themselves, with the engine at another address, and that an unknown build stays unchanged.

Seen in the native host: single selection, drag selection, move order, command menu, mini map jump, leader key, Space, Esc, both pointers with their animations, scrolling by key and edge, edge scrolling off, 200 % speed. UNVERIFIED: a real window with fractional desktop scaling, moving between monitors, pointer confinement, controller.
