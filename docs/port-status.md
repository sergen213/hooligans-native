# Status of the rewrite

**The original program still runs inside ours.** This page counts how much of it has been replaced by C++ written for this project. Why and how:
[architecture-decisions.md](architecture-decisions.md), section 1.

State of 2026-12-24, computed by `tools/port_inventory.py`:

| Module | Functions to rewrite | KB | Rewritten | KB rewritten | Share of the code | Compared, no difference | Still original |
|---|---:|---:|---:|---:|---:|---:|---:|
| `Hooligans.exe` | 3906 | 556 | 2079 | 193 | 34.7 % | 1853 | 1827 |
| `Logix.dll` | 2319 | 337 | 1739 | 235 | 69.8 % | 1266 | 580 |
| `XIIIGame.dll` | 443 | 117 | 443 | 117 | 100.0 % | 27 | 0 |
| `XIIIConnection.dll` | 61 | 8 | 61 | 8 | 100.0 % | 0 | 0 |
| **Together** | **6729** | **1018** | **4322** | **553** | **54.3 %** | **3146** | **2407** |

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
| `src/base` | arrays, texts, lists, tree of objects, references, class registry, loading and saving of objects, random numbers; pictures, animation, drawing, pages, levels and the engine's main loop | no difference in missions 1, 2, 4 and 11 (138,956 comparisons of all parts together) and in 30 unit tests that run both versions | 390 of 724 addresses of the program are not compared in a mission; the largest: making the system font, writing pictures, preloading a level |
| `src/triggers` | events, conditions, actions and goals of the missions | all 495 functions, no difference: 47,782 comparisons in tests that run both versions on the objects of all 11 levels, and four missions. About 65 of them are reached in the missions | – |
| `src/ui` | sprites, controls, buttons, fonts, text fields, scroll bars, films in a page, effects, water | in the same missions, and 523 of 557 functions beside the original in tests | films in a page only as a whole; `XIIIItem::pop_up_at`, pausing a film: never reached |
| `src/logic` | the rules of the game: men, orders, fights, ways, police, shops, goods | in the same missions | 616 connected functions that no mission reaches; tests that run both versions are being written |
| `src/platform` | pictures, sound, music, films, files, archives, input, the main loop; replaces `XIIIGame.dll`, which is **no longer loaded** | 21 tests beside the original library: a third of the pictures, all 200 masks, 50 sounds, the music, random input | counted as "rewritten". Of its 285 exported functions the game calls 179, and only these exist here; the other 106 and what only they use count as rewritten because nothing is left to do |
| `src/match` | orders, settings and players in network games | matches with the original on the other side; 28 tests of the message checks | not compared function by function |
| `src/net` | network games: searching, hosting, joining, sending; replaces `XIIIConnection.dll`, which is **no longer loaded** | beside the original library in tests, all 26 functions | counted as "rewritten", because calls to the network cannot be compared inside the game |

Beside that, with the rewritten functions in use: missions 1 to 6, 8, 9 and 11 end at the recorded step with the recorded random number, and a game saved at
the same step is equal to the save of the original in all 222,330 bytes except the time of saving. Each side loads the save of the other.

Three matches between two programs on one computer stay equal on both sides (random number at steps 500 and 700): ours with ours, both without
the two replaced files, and the original as host and as guest.

Three menu pages (title, main menu, season) are equal to the original pixel by pixel, also with other contents of unused memory. Comparing
functions cannot show this kind of fault: until 2026-12-24 the menu buttons had the wrong colour although no function differed.

Mission 7 has not been played with the rewritten functions yet.

## Repeat it

```
scripts/tests/port_check.sh PROGRAM GAME_DIR victory EMPTY_FOLDER
scripts/tests/save_check.sh PROGRAM GAME_DIR EMPTY_FOLDER
scripts/tests/menu_check.sh PROGRAM GAME_DIR NEW_FOLDER
tools/port_inventory.py GAME_DIR LISTS_DIR --report EMPTY_FOLDER/report --markdown
```

`LISTS_DIR` holds a function list for each module, made with a disassembler from your own files.
