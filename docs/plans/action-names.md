# Names in the action menu

**Problem.** The menu of the right mouse button shows only icons. Nobody can tell which one loots, burgles or throws without the manual.

| Point | Decision |
|---|---|
| Names | Every icon that can be pointed at has its name beside it at once: left of the icons on the left, right of those on the right, above the top one, below the bottom one |
| Icon in the middle | It has neighbours on all sides, so its name stands below the whole menu |
| Pointed at | The name of the icon under the pointer is bright, the others are paler |
| Arrows for pushing | One name for all eight |
| Words | Those of the manual, spelled as there; our own only where it has none, and that is only "Go berserk", which no map offers. English, like the rest of the game |
| Readable | The game's own small font on a dark ground, on every map |
| At the borders | Names stay inside the view and never cover an icon |
| When | They come and go together with the icons; the icons, their places and what a click hits stay as they are |
| Setting | `display.action_names` |

**Work**
1. `src/play/action_names.{h,cpp}`: words by `Command`, places of the names (a plain function without the game), drawing.
2. Setting, launcher row with German and Turkish, wiring in `src/app/session.cpp`.
3. Tests of the places: no name covers an icon or another name for each kind of target, nor leaves the view at its borders.

**Done when** each kind of target (own and foreign person, building, vehicle, object, ground, barricade) was seen with its names, also zoomed
and at the borders, and the general rules hold.
