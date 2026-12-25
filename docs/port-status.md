# Status of the rewrite

**The original program still runs inside ours.** This page counts how much of it has been replaced by C++ written for this project. Why and how:
[architecture-decisions.md](architecture-decisions.md), section 1.

State of 2026-12-24, computed by `tools/port_inventory.py`:

| Module | Functions to rewrite | KB | Rewritten | KB rewritten | Share of the code | Compared, no difference | Still original |
|---|---:|---:|---:|---:|---:|---:|---:|
| `Hooligans.exe` | 3906 | 556 | 1281 | 102 | 18.4 % | 1154 | 2625 |
| `Logix.dll` | 2319 | 337 | 987 | 126 | 37.3 % | 971 | 1332 |
| `XIIIGame.dll` | 443 | 117 | 37 | 8 | 6.4 % | 32 | 406 |
| `XIIIConnection.dll` | 61 | 8 | 61 | 8 | 100.0 % | 0 | 0 |
| **Together** | **6729** | **1018** | **2366** | **243** | **23.9 %** | **2157** | **4363** |

C library in the four files: 1299 functions, 245 KB; 219 replaced, or gone with a file that is no longer needed.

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
| `src/base` | arrays, texts, lists, tree of objects, references, class registry, loading and saving of objects, random numbers; pictures, animation, drawing, pages, levels and the engine's main loop | no difference in five missions (105,246 comparisons of all parts together) and in 30 unit tests that run both versions | 390 of 724 addresses of the program are not compared in a mission; the largest: making the system font, writing pictures, preloading a level |
| `src/triggers` | events, conditions, actions and goals of the missions | all 495 functions, no difference: 47,782 comparisons in tests that run both versions on the objects of all 11 levels, and four missions. About 65 of them are reached in the missions | – |
| `src/net` | network games: searching, hosting, joining, sending; replaces `XIIIConnection.dll`, which is **no longer loaded** | beside the original library in tests, all 26 functions | counted as "rewritten", because calls to the network cannot be compared inside the game |

Beside that, with the rewritten functions in use: missions 1 to 6, 8, 9 and 11 end at the recorded step with the recorded random number, and a game saved at
the same step is equal to the save of the original in all 222,330 bytes except the time of saving. Each side loads the save of the other.

Two matches between two programs on one computer stay equal on both sides (random number at steps 500 and 700): both with our network code and
without the original file, and the original as host with our code as guest.

Three menu pages (title, main menu, season) are equal to the original pixel by pixel, also with other contents of unused memory. Comparing
functions cannot show this kind of fault: until 2026-12-24 the menu buttons had the wrong colour although no function differed.

`src/logic`, the rules of the game, is in the repository but **not in use and not counted**: with it mission 4 ends differently, and the cause is
not found yet. The triggers use its descriptions of the game's objects.

## Repeat it

```
scripts/tests/port_check.sh PROGRAM GAME_DIR victory EMPTY_FOLDER
scripts/tests/save_check.sh PROGRAM GAME_DIR EMPTY_FOLDER
scripts/tests/menu_check.sh PROGRAM GAME_DIR NEW_FOLDER
tools/port_inventory.py GAME_DIR LISTS_DIR --report EMPTY_FOLDER/report --markdown
```

`LISTS_DIR` holds a function list for each module, made with a disassembler from your own files.
