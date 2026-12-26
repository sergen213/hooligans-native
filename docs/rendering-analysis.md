# Rendering

How the original draws, and what a picture larger than 1024x768 needs. Reference edition: the USA files. Addresses are those of a disassembler at the module's preferred base: *exe* = `Hooligans.exe` (0x400000), *engine* = `XIIIGame.dll` (0x10000000). "Seen" means observed in the native host, headless; everything else is read from the code.

## Picture size

- The engine reads `ScreenWidth` and `ScreenHeight` from `XIIIHooligans.ini` (engine 0x10005130) and rounds them down to its own table (0x100055b6): 640x480, 800x600, 960x720, 1024x768, 1152x864, 1280x960, 1280x1024, 1600x1200. 1280x720 becomes 960x720. The settings program and the manual offer 640x480, 800x600 (default) and 1024x768 only.
- `ScreenWidth()` / `ScreenHeight()` (engine 0x1000d9f0, 0x1000da00) are called once, in the application constructor (exe 0x451150). It keeps them at +0xa8 and +0xac; the application object is at exe 0x546b18 and 0x545210. Everything below reads those two fields.
- All DirectDraw surfaces and clipping (`CreateViewport`, engine 0x1000dfe0) follow the size. No buffer with a fixed size was found.

| Part | Behaviour at other sizes |
|---|---|
| City view | Always the whole picture: 0,0,width,height (exe 0x407060, globals 0x5460a0/a4/b0/b4). Shows more city, nothing is scaled |
| Tile cache | Allocated for (width+39)/40+1 by (height+39)/40+1 tiles of 40x40 (exe 0x4350e0) |
| Panels of a mission | Rectangles with negative values counted from the right or bottom edge (exe 0x4199f0, 0x419950): mini map, info box and messages stay at the bottom left |
| Minimap frame, centring, limits of the camera | Computed from the view size (exe 0x437260, 0x436e20) |
| Loading pictures, in-game menu text | Centred from the size (exe 0x457770, 0x437e80) |
| Menus, briefing, films | Laid out for 640x480. Their offset (exe 0x545fb8, 0x545fbc) is set for widths 800 and 1024 only, otherwise 0,0 (exe 0x4244ee) |
| Picture behind the menus | One bitmap each for 640, 800 and 1024 (exe 0x424b3a), copied to 0,0 (exe 0x423ca5) |
| Black sheet behind films | Same three sizes (exe 0x424d4d) |

`src/game/viewport.cpp` changes exactly these last three places and jumps over the table (engine 0x100055bc to 0x100056de). The menu offset becomes (size - 640x480) / 2, which gives the original values for 800 and 1024. Behind the menus the 1024x768 map picture is enlarged until it covers the picture, with its shape kept.

Menus, films and loading pictures stay 640x480 in the middle of a large picture. With the wide aspect the window therefore shows only the part around them, enlarged until 640x480 fills it (`Layout::page` in `src/app/layout.h`). Whether a picture is such a page follows from the state of the game (`src/game/scene.cpp`), never from its pixels.

### Limits

The camera clamps to `map - view`, which goes wrong when the view is larger than the map (exe 0x436e20). Map sizes in the `Map` entry of the level files, same in both editions: level 11 is the smallest with 2120x960; levels 2 and 9 and multiplayer level 2 are 1080 high; the largest are 4000x1960. So a picture may be 640x480 to 2120x960. The original's own 1600x1200 is higher than six of the eighteen levels.

At 16:9, 16:10 and 21:9 every height up to 960 stays inside. At 32:9 the width limit is reached above 596 lines; `picture_size` then keeps the width at 2120 and the window shows bars.

### Does a larger view reveal hidden information?

No visibility system was found. The view culls by rectangles only (class `HGView`, exe 0x43cb20, 0x43cf80), the mini map draws all units, and scrolling shows every part of the map at any time in the original. A wider view saves scrolling; it shows nothing the player could not look at. Orders and the simulation (`Logix.dll`) never receive the view size.

## Order of drawing

One timer step (exe 0x4510d0) runs, in this order: network and level logic, `BeginScreenUpdate`, all levels and their children, `EndScreenUpdate` (exe 0x4544d0). There are no dirty rectangles: the whole picture is drawn again in every step, 12 per 1000 ms at default speed (seen: 81 to 83 ms). `HandleMessages` is called inside the step, so input is also handled 12 times per second.

1. `BeginScreenUpdate` (engine 0x1000da20) fills or copies the background when one is set.
2. Tile layer (`HGTileLayer`): the cached tiles. When the camera moves by whole tiles the cache is copied onto itself and only the new row or column is drawn (exe 0x435380). Water tiles are drawn again every second step (exe 0x435330).
3. Thing layer (`HGThingLayer`): units, vehicles, buildings and their shadows, in depth order.
4. Projectile layer (`HGProjectileLayer`), then panels, menus, texts and, in missions, the pointer sprite.
5. `EndScreenUpdate` (engine 0x1000daa0): reports pointer moves over regions that changed, draws the engine's pointer, then `Flip`.

A sprite is drawn by exe 0x464140 through exe 0x44dd10: plain copy, copy with a source colour key (magenta), or a blend in software on the locked back buffer. `BlendPlain`, `BlendTransparent`, `BlendAlpha` (engine 0x10010f50, 0x10011100, 0x10012750) use a constant factor, the same with a colour key, and a separate alpha picture.

### Units and buildings

A plain sort by the lower edge is not what the game does. Every step (exe 0x43e690) it rebuilds the layer:

1. Each building or other large object keeps the list of its own sprites and, from the points of its ground map, its bounding box and the topmost occupied row for each column of 20 pixels (exe 0x43d520).
2. A unit that stands inside the box of an object and behind its outline in that column is moved into that object's group (exe 0x43d300, 0x43e450).
3. The large objects are sorted against each other by floor level, then by the outline in the first column both share, then by position (exe 0x43d6d0).
4. Everything is sorted by exe 0x43d980: floor level first, then the row on the ground, then the column, then the address. Between a unit and a large object the outline decides (exe 0x43d1b0): the unit is behind when its ground row is above the outline in its column, and it then also comes before all objects sorted after that one.
5. The children of the layer are linked again in the sorted order and drawn from back to front.

Shift+0 in a mission draws the original's own debug boxes for this: boxes of large objects in white, feet of units and small things in blue, or in other colours when they are behind or inside a large object (exe 0x43e850, 0x43ea60).

A native renderer must keep this order as it is. It is done in the guest, so the host only sees the finished picture.

### Shadows

The original has two kinds. Trees, lamps, benches, billboards, market stalls and some other things have a shadow painted on the ground tiles. People can have a dark spot under them, which a new player profile leaves off. Houses, vehicles, containers and walls have nothing.

The painted light is the same on all 18 maps. Measured by laying the pictures of the trees and lamps of a map flat on its ground and looking for the direction in which they cover its dark places best:

| Maps | Shadow of one pixel of height, to the left | up |
|---|---|---|
| campaign 1 to 10, multiplayer 1 to 7 (32 to 170 trees and lamps each) | 0.04 to 0.09 | 0.37 to 0.41 |
| campaign 11 (7 lamps, not reliable) | 0.09 | 0.63 |

The width stays, so the picture is only flattened. The darkest parts keep 58 to 71 % of the light.

With `display.cast_shadows` (off in Classic) `src/play/shadows.cpp` adds the shadows of houses, vehicles and people with this light (0.07 and 0.40), and hides the dark spots. They are drawn after the ground and before the things, so they never lie on a wall or a roof. The light comes almost from the front: the shadow of a house lies behind the house, and only a narrow strip on its left is seen. For the same reason containers, walls and shelters got none; theirs would be hidden.

A shadow is the present picture of the thing, laid flat on the ground (`src/play/shade.cpp`). For people the ground is the row of the feet. For houses and vehicles it follows from the lower edge of the picture, at most half as steep as it is long, because walls run along the axes of the map; what lies higher, such as awnings and arms of cranes, does not touch the ground. Somebody who stands in the shadow of a house or a vehicle is drawn darker.

Shadows only read the state of the game. Houses that are painted on the ground, such as the station and the stadium of mission 1, are no things and cast none. Tests: `tests/play/test_shade.cpp`.

## Checks

`tests/app/check_viewport.sh` plays the first minute of level 1 headless at several sizes and saves pictures to look at.

Seen in the native host (USA files, headless, level 1): menus, briefing, film and mission at 1024x768, 1280x720, 1280x960, 1720x720 and 2096x590; in-game menu at 1280x720; scrolling to the edges of the map at 1280x720 and 2096x590. Levels 1 to 11 at 1064x600 and level 11 also at 1704x960, 1280x960, 2120x888 and 2120x596: start picture looked at, and the view reaches 0,0 and map size minus picture size. UNVERIFIED: multiplayer screens, statistics pages, the options page, a real window.
