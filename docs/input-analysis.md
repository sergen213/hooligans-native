# Input

How the original turns mouse and keys into actions. Same conventions as in [rendering-analysis.md](rendering-analysis.md).

## From Windows to the game

- `HandleMessages` (engine 0x1000d340) pumps the queue once per timer step, 12 times per second. A click takes effect up to 83 ms later; that is the original.
- The window procedure keeps the pointer position from `WM_MOUSEMOVE` (engine 0x10047d98/9c, 16 bits each) and never asks Windows for it in full screen. Only windowed mode calls `GetCursorPos`. `SetCursorPosition` exists in the engine (0x10014fa0), but the program does not import it: the game never moves the pointer.
- A region is a rectangle of a control. A pointer move (engine 0x10003770) first reports *leave* and *enter* for every region it left or entered, whatever lies on top, then *move* from the top region down until one handles it.
- Buttons (engine 0x100033f0 down, 0x10003580 up) go from the top down in the same way. A click needs press and release in the same region. It is a double click when the press before was made with the same button at most 500 ms before this release. `WM_LBUTTONDBLCLK` is ignored, and the window class does not ask for it.
- Flags of an event: 1 left, 2 right, 4 Shift, 8 Ctrl, 0x10 middle, 0x20 Alt, 0x40 Windows key.
- Shift and Ctrl reach a mouse action only through the flags of the mouse message (`MK_SHIFT`, `MK_CONTROL`), not through the key state. The host must set them in every mouse message.
- Any key that goes down, Alt and Enter included, ends a film or a briefing film.
- The mouse wheel has no handler, and the Pause key does nothing. With `input.wheel_zoom` the window uses the wheel itself; the game never hears of it.

## Mouse in a mission

| Action | Effect | Code (exe) |
|---|---|---|
| Left click on a unit | Selects it; Shift adds, Ctrl removes | 0x408450 |
| Double click on a unit | Selects its group | 0x408450, `GenerateGroupSelectionOrder` |
| Left drag | Rectangle with a one pixel frame. Selects every own unit whose rectangle touches it; Shift adds, Ctrl removes. Both sides must be longer than 3 pixels | 0x46c7b0, 0x46c8a0, 0x444320, 0x409340 |
| Left click on a building or a foreign unit | Shows it in the info box | 0x408450 |
| Right click | Default command for the target, or move. Ctrl runs, Shift appends to the orders. The marker lies on the centre of the cell at (x + 10) / 20, (y + 5) / 10 | 0x4082c0, 0x409570 |
| Right button held | Command menu around the pointer after 3 steps; release over an icon chooses it | 0x409e80 |
| Left click on the mini map | Centres the view there | 0x40afa0 |
| Right click on the mini map | Moves the selection there | 0x40afa0 |

A left click goes from the front to the back until a person of a player takes it; vehicles act and pass it on, people of nobody only pass it on. For people the whole rectangle counts, for riot police and vehicles only the pixels that are seen. `display.health_bars` marks by this rule. A left click on the ground does nothing.

With `display.action_names` (off in Classic) each icon of the right-button menu that can be pointed at has its name beside it. The bright one is the order that letting go gives.

With `input.easy_selection` (off in Classic) a left click that reaches the ground takes the nearest person of a player whose middle is at most 16 pixels away: the own one at the same distance, then the one in front. Whatever lies exactly under the pointer wins if a click does something with it. The right button is unchanged. The click takes the person who was marked in the picture that the player saw when the button went down; the number of that picture's places travels with the mouse event (`Scene::places`, `MousePlace::places`).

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
| F8 | Ends the tutorial. While it runs it refuses to attack, loot or throw at a pub in every lesson (exe 0x430210). With `gameplay.tutorial_hint` (off in Classic) each refusal also names this key |
| F3 | Looks for `save\save0.x13` and would load it without asking. The game never writes that name, so nothing happens (tested) |
| F5, F9, F3 | Ours, with `gameplay.quick_save` (off in Classic, single player only): save, load, load. Taken in `running::on_key` before the tutorial and the game see them; repeats are ignored |
| P, Pause | Ours, with `gameplay.speed_keys` (off in Classic, single player only): pause with the city in view |
| + and -, Backspace | Same setting: speed in five stages, back to the slider. In the main block the sign that the layout prints counts; where it shares a key with a digit or "select all", the free key beside Backspace takes it (`src/app/signs.h`). All other keys as before |
| Tab (held) | Ours, with `display.health_bars` (off in Classic): a bar with the health above everybody in view. Not together with Alt |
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

With smooth scrolling (`input.smooth_scroll`, off in Classic) the step only decides how far the view goes. Until the next step is due the game draws more pictures, each as soon as the window has taken the last one, and moves the view by the time that has passed. Animations, input and the news about the mouse wait until the last of these pictures (`XIIIEngine::Own::animate`), so the game finds the view, the sprites and the mouse exactly where the original has them after its single picture. With smooth movement (`display.smooth_movement`) people and vehicles glide, too; the mouse finds them at their new place at once, only the drawing is up to 83 ms behind. Without a window, and while a script stops or speeds up the steps, the view jumps as in the original.

A pointer that leaves the window while it is on a strip never sends *leave*. The host therefore posts one move away from the edge when the pointer leaves an unconfined window, when the window loses the focus, and while the pointer passes over a window without focus.

## Pointer

There are two pointers, both drawn into the picture once per step:

1. The engine's (`LoadCursor`, `SelectCursor`, `SetCursorOffset`, `EnableCursor`, engine 0x10014c90 to 0x10015010), used in the menus. `EndScreenUpdate` draws it last. Transparent colour: magenta.
2. In missions the engine's pointer is off and a sprite of the program follows the mouse (class `HGMouse`, object at exe 0x5451c8, step function 0x41ae60). It has one picture for the normal pointer and an animation of seven pictures each for two kinds of targets. A text beside it shows the money in a building.

`src/game/cursor.cpp` hands both to the desktop as pictures with their hot spot: it skips the engine's drawing (engine 0x1000dd1f) and sets the "do not draw" flag of the sprite (+0xb8). The text stays in the picture and still follows once per step.

With the native pointer the window also draws the selection rectangle (`src/app/box.h`), from the place where it began to the present place of the pointer. The game's selector (`src/ui/selector.cpp`) then draws no lines, but still decides when a rectangle begins and ends and who is inside. `src/game/scene.cpp` hands its start to the window together with each picture, because scrolling moves it. The panels are drawn once more over the lines, as in the original.

## Zoom

`input.wheel_zoom`, off in Classic, needs the native pointer. The game goes on drawing its whole picture; the window shows a part of it enlarged and lays the panels over it in their usual size.

- **Which part** (`src/app/city_view.h`): it lies anywhere in the picture, and scrolling does not move it there. When the picture has come to the border of the map, the window moves the part on to the border of the picture, at the same speed. A jump of the view puts its target in the middle of the part (`mission::looks_at`).
- **City and panels apart** (`src/game/zoom.cpp`): the areas under the panels are saved before the panels are drawn. **Whatever is drawn over the city in a mission must be listed in `find_areas()`, or it is enlarged with the city.**
- **Mouse**: each event says whether it belongs to the city or to the panels, at which border of the window it is and which place on the map it means (`MousePlace` in `src/platform/events.h`). This is fixed when the event happens, from the picture that the player sees. Where a button goes down decides until it goes up.
- At zoom 1 the window draws exactly what it draws without the setting.

## Host keys and focus

- F10 (overlay), F11 and Alt+Enter (full screen) and F12 (screenshot) stay in the host: the game sees neither press nor release. Alt is sent only together with the next key or mouse button, so Alt+Tab and Alt+Enter do not end a film.
- When the window loses the focus, all keys and buttons go up, the pointer leaves the scroll strips and the confinement ends. It starts again with the focus.

## Controller

`src/app/display.cpp`. The original knows no controller; the host turns it into mouse and keys, only while the window has the focus.

| Control | Effect |
|---|---|
| Right stick | Pointer |
| Left stick, D-pad | Arrow keys: scroll |
| A, right trigger | Left button |
| B, left trigger | Right button |
| Left shoulder, right shoulder | Shift (add, append), Ctrl (remove, run) |
| X | Space: panels |
| Y | Select all units |
| Start | Esc |
| Back / View | On-screen keyboard |
| Right stick pressed | City at twice its size, and back |

Two controls of the same action count as one press. Focus loss and unplugging let everything go. The buttons can be changed only through SDL's own mapping (`SDL_GAMECONTROLLERCONFIG`). There is no radial menu.

## Tests

- `tests/app`: window to game and back for 14 window sizes, 8 picture sizes and desktop scales 100 to 200 %.
- `tests/game`: picture sizes, scroll scaling, pointer enlargement; with `HGN_GAME_DIR` also the changes themselves, with the engine at another address, and that an unknown build stays unchanged.

- `tests/win32/input_test.cpp`: Shift and Ctrl in mouse messages, and their end with the focus.

Seen in the native host, headless: single selection, drag selection, move order, command menu, mini map jump, leader key, Space, Esc, both pointers with their animations, scrolling by key and edge, edge scrolling off, 200 % speed.

Seen in a real window in a private KWin session (Wayland), compared with the state of the game: selection, drag and orders at desktop scale 1.5, after resizing and in full screen; Shift, Ctrl and Alt with mouse and digits; full screen keys, focus changes and confinement in menu, film and mission; the native pointer in a picture taken by the compositor; the controller through SDL's virtual joystick.

UNVERIFIED: a physical controller, the Steam Deck, moving the window between monitors with different scales, a real X11 session.
