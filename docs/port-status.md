# Status of the rewrite

**The original program still runs inside ours.** This page counts how much of it has been replaced by C++ written for this project. Why and how:
[architecture-decisions.md](architecture-decisions.md), section 1.

State of 2026-12-25, computed by `tools/port_inventory.py`:

| Module | Functions to rewrite | KB | Rewritten | KB rewritten | Share of the code | Compared, no difference | Still original |
|---|---:|---:|---:|---:|---:|---:|---:|
| `Hooligans.exe` | 3914 | 559 | 3495 | 466 | 83.4 % | 2678 | 419 |
| `Logix.dll` | 2319 | 337 | 2018 | 291 | 86.4 % | 1288 | 301 |
| `XIIIGame.dll` | 443 | 117 | 443 | 117 | 100.0 % | 27 | 0 |
| `XIIIConnection.dll` | 61 | 8 | 61 | 8 | 100.0 % | 0 | 0 |
| **Together** | **6737** | **1021** | **6017** | **882** | **86.4 %** | **3993** | **720** |

C library in the four files: 1299 functions, 245 KB; 546 replaced, or gone with a file that is no longer needed.

* **Functions to rewrite**: functions of the game and its engine. Many exist several times; functions with the same code that
  call the same functions count once, for the first module that has them. Not counted: the C library and small helpers of the compiler.
* **Rewritten**: every copy in every module is connected to the C++ function.
* **Compared, no difference**: original and C++ function ran from the same state at least once while a mission was played, and result and changed
  memory were equal. It is strong evidence, not a proof for inputs that never came up.

## How to read the numbers

The share of the code says more than the number of functions. Many functions are tiny: 801 of the rewritten ones only register the names of
classes and their properties, and about 260 more load, save or delete single members and objects.

The rewritten part still leans on the original program. Its class and property names, the tables of virtual functions and the objects
themselves are in the memory of the original modules (`src/base/schema_table.inc` holds their addresses). That goes away part by part when a
class has no original code left. So even a function counted as rewritten does not run without the original files yet.

## What has been compared

| Part | What it does | Comparisons | Not compared yet |
|---|---|---:|---|
| `src/base` | arrays, texts, lists, tree of objects, references, class registry, loading and saving of objects, random numbers; pictures, animation, drawing, pages, levels and the engine's main loop | no difference in missions 1, 2, 3, 4, 8 and 11 (246,610 comparisons of all parts together) and in 30 unit tests that run both versions | 390 of 724 addresses of the program are not compared in a mission; the largest: making the system font, writing pictures, preloading a level |
| `src/triggers` | events, conditions, actions and goals of the missions | all 495 functions, no difference: 47,782 comparisons in tests that run both versions on the objects of all 11 levels, and four missions. About 65 of them are reached in the missions | – |
| `src/ui` | sprites, controls, buttons, fonts, text fields, scroll bars, films in a page, effects, water | in the same missions, and 523 of 557 functions beside the original in tests | films in a page only as a whole; `XIIIItem::pop_up_at`, pausing a film: never reached |
| `src/logic` | the rules of the game: men, orders, fights, ways, police, shops, goods | in the same missions | about 120 of 1501 functions are not compared directly; tests that run both versions cover the others |
| `src/opponents` | the computer opponents and what they know, plan and order | in the same missions, and 55 tests on all 11 levels beside the original | 78 functions only run inside others that were compared, or only in the missions |
| `src/screens` | the pages of the menu, the statistics, the tutorial | in the same missions and menu tours; pictures of the pages beside the original; 6 tests | about 286 of 501 connected functions did not run on their own in a comparison; pages of network games |
| `src/play` | a mission on the screen: things, pictures of men, ground, layers, water, loading | in the same missions; 266 of 301 functions compared one by one; pictures of missions 1 and 4 are as close to the original as two original runs to each other | loading, pausing, real sound: only by missions and pictures |
| `src/platform` | pictures, sound, music, films, files, archives, input, the main loop; replaces `XIIIGame.dll`, which is **no longer loaded** | 21 tests beside the original library: a third of the pictures, all 200 masks, 50 sounds, the music, random input | counted as "rewritten". Of its 285 exported functions the game calls 179, and only these exist here; the other 106 and what only they use count as rewritten because nothing is left to do |
| `src/match` | orders, settings and players in network games | matches with the original on the other side; 28 tests of the message checks | not compared function by function |
| `src/net` | network games: searching, hosting, joining, sending; replaces `XIIIConnection.dll`, which is **no longer loaded** | beside the original library in tests, all 26 functions | counted as "rewritten", because calls to the network cannot be compared inside the game |

Beside that, with the rewritten functions in use: missions 1 to 9 and 11 end at the recorded step with the recorded random number, and a game saved at
the same step is equal to the save of the original in all 222,330 bytes except the time of saving. Each side loads the save of the other.

Three matches between two programs on one computer stay equal on both sides (random number at steps 500 and 700): ours with ours, both without
the two replaced files, and the original as host and as guest.

Three menu pages (title, main menu, season) are equal to the original pixel by pixel, also with other contents of unused memory. Comparing
functions cannot show this kind of fault: until 2026-12-24 the menu buttons had the wrong colour although no function differed.

## What a comparison cannot show

Comparing functions goes on with the original's result, so some mistakes only appear when a mission is played with our functions alone. Found this way:
a name compared with capital and small letters as different, which gave cars of mission 8 the wrong kind; a missing check for a thing without
pictures, which crashed missions 3 and 8; buttons that did not notice a new background. Therefore all recorded missions are played for every change, and
`tools/port_audit.py` checks for all connected functions how many arguments the original removes and whether a caller reads a result that ours does not give.

In network games one difference is open: when a guest runs in check mode, one received message leaves the badges of the teams unset with ours.

## Repeat it

```
scripts/tests/port_check.sh PROGRAM GAME_DIR victory EMPTY_FOLDER
scripts/tests/save_check.sh PROGRAM GAME_DIR EMPTY_FOLDER
scripts/tests/menu_check.sh PROGRAM GAME_DIR NEW_FOLDER
tools/port_audit.py GAME_DIR EMPTY_FOLDER/report
HGN_LEFTOVER=FILE HGN_LEFTOVER_LIST=INVENTORY.tsv scripts/tests/port_check.sh PROGRAM GAME_DIR victory NEW_FOLDER - native
tools/port_inventory.py GAME_DIR LISTS_DIR --report EMPTY_FOLDER/report --markdown
```

The last line overwrites all machine code of the original with stop instructions, except the jumps into ours, and lists each original function that
runs all the same (both paths absolute). On 2026-12-25 these were 765 in seven missions, 571 of them functions of the game and the others the C library.
The rewrite is complete when the list stays empty.

`LISTS_DIR` holds a function list for each module, made with a disassembler from your own files.
