# Status of the rewrite

**The rewrite is complete: the game is C++, and nothing of the original program runs or is installed.** This page counts what was rewritten and
says how it was compared. Why and how: [architecture-decisions.md](architecture-decisions.md), section 1.

Coverage of the USA inventory, computed by `tools/port_inventory.py`:

| Module | Groups | KB | Rewritten | KB rewritten | Share of the code | Compared, no difference | Unmapped |
|---|---:|---:|---:|---:|---:|---:|---:|
| `Hooligans.exe` | 3918 | 561 | 3918 | 561 | 100.0 % | 2992 | 0 |
| `Logix.dll` | 2319 | 337 | 2319 | 337 | 100.0 % | 2011 | 0 |
| `XIIIGame.dll` | 443 | 117 | 443 | 117 | 100.0 % | 27 | 0 |
| `XIIIConnection.dll` | 61 | 8 | 61 | 8 | 100.0 % | 0 | 0 |
| **Together** | **6741** | **1023** | **6741** | **1023** | **100.0 %** | **5030** | **0** |

Exception entries implemented inside their parent functions: 5.

C library in the four files: 1299 functions, 245 KB; 548 replaced, or gone with a file that is no longer needed.

* **Groups**: the inventory counts copies with matching instructions and callees once, for the first module that has them.
  It separates the main C runtime and compiler helper ranges. A few runtime routines mixed into game code remain in the count.
* **Rewritten**: every copy has a native implementation, including the two platform libraries replaced as a whole (see below).
  A separately listed exception path belongs to its enclosing function, not to a second callable function.
* **Compared, no difference**: at least one copy ran beside the original with matching result and changed memory, and none differed.
  A comparison of the parent does not count as a comparison of the exception path. Results depend on which reports are supplied.
  The table combines the previous 32 reports, 52 reports from focused tests and 10 recorded mission openings.

## How to read the numbers

The last 34 groups span 44 addresses. Of these, 39 are callable. Five use the stack frame of another function. They appear as
`in_parent` in `--out`, with the name and address of the parent. The tool takes this information from the installed bindings in
the report, not from a list of known addresses.

The original save reader throws to the loader when an optional part is missing. Native code returns an error to the loader
instead. When running the original loader, the comparison build leaves that call intact so the exception can reach its handler.
The reader is tested through native loads, not counted as an independent match.

| Entries | What the original does |
|---:|---|
| 18 | Jump to a base destructor without deleting the object. The caller handles deletion. |
| 11 | Set radians per degree at startup, ten by multiplication and one by division. |
| 5 | Handle exceptions or return from an enclosing function. `0x404c50` is part of loading a save, not a callable function. |
| 4 | Read a save member, find the selected file, log a list error or release the network start buffer. |
| 3 | Grow a property list, release a path search's point list or measure a waypoint segment. |
| 3 | Uppercase a string or destroy array elements in reverse order, including cleanup after an exception. |

Groups describe similar instructions, not necessarily the same class. For example the jump at `0x447220` goes to the `XIIIObject`
destructor, not the `Event` destructor named for another copy. Reading these entries is not the same as running a comparison.
The inventory is not a measure of how much of the original binaries a decompiler can recover.

The share of the code says more than the number of functions. Many functions are tiny: 801 of the rewritten ones only register the names of
classes and their properties, and about 260 more load, save or delete single members and objects.

Names of classes and properties, tables of virtual functions and variables are built from descriptions in C++ (`src/image`, `src/base/schema_table.inc`).
`tests/image` compares them with the original files entry by entry.

## What has been compared

| Part | What it does | Comparisons | Not compared yet |
|---|---|---:|---|
| `src/base` | arrays, texts, lists, tree of objects, references, class registry, loading and saving of objects, random numbers; pictures, animation, drawing, pages, levels and the engine's main loop | no difference in missions 1, 2, 3, 4 and 8 (215,071 comparisons of all parts together) and in 30 unit tests that run both versions | 390 of 724 addresses of the program are not compared in a mission; the largest: making the system font, writing pictures, preloading a level |
| `src/triggers` | events, conditions, actions and goals of the missions | all 495 functions, no difference: 47,782 comparisons in tests that run both versions on the objects of all 11 levels, and four missions. About 65 of them are reached in the missions | – |
| `src/ui` | sprites, controls, buttons, fonts, text fields, scroll bars, films in a page, effects, water | in the same missions, and 523 of 557 functions beside the original in tests | films in a page only as a whole; `XIIIItem::pop_up_at`, pausing a film: never reached |
| `src/logic` | the rules of the game: men, orders, fights, ways, police, shops, goods | in the same missions, and 1,766 of 1,951 connected functions beside the original in tests on all 11 levels | the others mostly run only inside a compared function |
| `src/opponents` | the computer opponents and what they know, plan and order | in the same missions, and 55 tests on all 11 levels beside the original | 78 functions only run inside others that were compared, or only in the missions |
| `src/screens` | the pages of the menu, the statistics, the tutorial | in the same missions and menu tours; pictures of the pages beside the original; 6 tests | about 286 of 501 connected functions did not run on their own in a comparison; pages of network games |
| `src/play` | a mission on the screen: things, pictures of men, ground, layers, water, loading; start and end of the game, saves | in the same missions; 266 of 301 functions compared one by one; pictures of missions 1 and 4 are as close to the original as two original runs to each other | loading, pausing, real sound: only by missions and pictures |
| `src/platform` | pictures, sound, music, films, files, archives, input, the main loop; replaces `XIIIGame.dll`, which is **no longer loaded** | 21 tests beside the original library: a third of the pictures, all 200 masks, 50 sounds, the music, random input | counted as "rewritten". Of its 285 exported functions the game calls 179, and only these exist here; the other 106 and what only they use count as rewritten because nothing is left to do |
| `src/match` | orders, settings and players in network games | matches with the original on the other side; 28 tests of the message checks | not compared function by function |
| `src/net` | network games: searching, hosting, joining, sending; replaces `XIIIConnection.dll`, which is **no longer loaded** | beside the original library in tests, all 26 functions | counted as "rewritten", because calls to the network cannot be compared inside the game |

Beside that, with the rewritten functions in use: missions 1 to 9 and 11 end at the recorded step with the recorded random number, and a game saved at
the same step is equal to the save of the original in all 222,330 bytes except the time of saving. Each side loads the save of the other.

Matches between two programs on one computer, a guest who leaves the lobby and a guest whom the host removes: ours with ours, and with the
original as host and as guest. The random number at steps 500 and 700 is equal on both sides.

Three menu pages (title, main menu, season) are equal to the original pixel by pixel, also with other contents of unused memory. Comparing
functions cannot show this kind of fault: until 2026-12-24 the menu buttons had the wrong colour although no function differed.

In the December 26 comparison runs, missions 1 to 9 and 11 were compared from beginning to end without a difference.
About 2,500 connected functions per mission ran on their own; the others only ran inside of these, in tests, or never.

Sanitizers on the whole game (missions 1, 2, 5 and 11, 2026-12-26) found two calculations that rely on numbers wrapping around, now written so
that every compiler does the same, and one crash of the original: leaving the page of a victory or defeat within its first two pictures.

## What a comparison cannot show

Comparing functions goes on with the original's result, so some mistakes only appear when a mission is played with our functions alone. Found this way:
a name compared with capital and small letters as different, which gave cars of mission 8 the wrong kind; a missing check for a thing without
pictures, which crashed missions 3 and 8; buttons that did not notice a new background. Therefore all recorded missions are played for every change, and
`tools/port_audit.py` checks for all connected functions how many arguments the original removes and whether a caller reads a result that ours does not give.

## Repeat it

Everything here needs a developer build and the four files of the USA program in GAME_DIR:

```
cmake -B build/compare -DCMAKE_BUILD_TYPE=Release -DHGN_COMPARE=ON && cmake --build build/compare
scripts/tests/port_check.sh PROGRAM GAME_DIR victory EMPTY_FOLDER
scripts/tests/save_check.sh PROGRAM GAME_DIR EMPTY_FOLDER
scripts/tests/menu_check.sh PROGRAM GAME_DIR NEW_FOLDER
scripts/tests/lan_check.sh PROGRAM GAME_DIR NEW_FOLDER
tools/port_audit.py GAME_DIR EMPTY_FOLDER/report
tools/port_inventory.py GAME_DIR LISTS_DIR --report EMPTY_FOLDER/report --markdown
```

`HGN_KEEP_FILES=1` uses our functions inside the original files instead of without them. A normal build refuses `HGN_PORT=check` and
`HGN_PORT=original`, so that nobody compares the game with itself.

`LISTS_DIR` holds a function list for each module, made with a disassembler from your own files.
