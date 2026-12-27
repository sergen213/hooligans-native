# Zoom with the mouse wheel

**Problem.** At 960 lines people are small. Fewer lines make everything larger, also the panels, and only after a new start. The wheel does nothing.

**Idea.** The game goes on drawing its whole picture. The window shows an enlarged part of it, and lays the panels over it in their usual size.

| Point | Decision |
|---|---|
| Range | 1 to 3 times; 1 is the whole picture as today |
| Steps | The wheel changes the size by a quarter, gliding for about 150 ms, towards the pointer. Over a panel: towards the middle. With the filter "whole multiples" each step makes a pixel of the game one pixel of the window larger |
| Mouse | One mapping in `src/app/layout.h` for drawing and clicks: over a panel the usual one, elsewhere the enlarged one. Where the button goes down decides until it goes up |
| Scrolling at the border | The border of the window counts, not that of the picture |
| Drawn enlarged | City, circles, bars, rectangle, command menu. Texts, panels, pointer and the money beside it keep their size |
| Command menu | Slides into the window when it would leave it. Until the pointer moves it still counts as the middle of the menu, so a release without a move gives the same order as before |
| Menus, films | Never enlarged. The zoom comes back with the mission; a new or loaded mission starts at 1 |
| Controller | The right stick button switches between 1 and 2 |
| Setting | `input.wheel_zoom`; needs `cursor=native`. With the pointer of the original the wheel does nothing, because that pointer is part of the picture |

## Which part is shown

The first idea was to derive the part from the place on the map: at its left border the left end of the picture, at the right one the right end. That
does not go together with "towards the pointer": the pointer would lose its place with each scroll. On a map that is as high as the picture the place
cannot even change.

Now the part lies anywhere in the picture, and **scrolling does not move it there**. The game scrolls its picture over the map, and the part goes along.
When the picture has come to the border of the map, the window moves the part on to the border of the picture, at the same speed. So everything can be
reached, the speed never changes, and nothing jumps. The state is only the zoom and the corner of the part (`src/app/city_view.h`).

A jump of the view (mini map, a leader pressed twice, a speech) puts its target in the middle of the part. For that the game reports the wanted place
before it is cut off at the border of the map (`mission::looks_at`). The frame on the mini map shows the part.

A save stores the middle of the picture, as in the original, not of the part. After loading the zoom is 1.

## City and panels apart

The picture of the game has the panels in it. An enlarged part near its lower border would show enlarged panels, and what lies under them would be missing.
So `src/game/zoom.cpp` saves the areas under the panels before they are drawn, and cuts out afterwards what was drawn over them. This costs 0.3 ms for a
picture and only happens while the city is enlarged.

The mouse has the same problem: a person who is visible in the window can lie under a panel of the game's picture. Each mouse event therefore says whether
it belongs to the city or to the panels, and at which border of the window it is (`MousePlace` in `src/platform/events.h`). It is fixed when the event
happens, from the picture that the player sees. When the map has been scrolled until the game takes a button out of its queue, the click still goes to the
place that was seen.

## State

Built and tested with software OpenGL in a private window. **Not tested:** Vulkan, a graphics card, a real controller.
