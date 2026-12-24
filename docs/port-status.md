# Status of the rewrite

**The original program still runs inside ours.** This page counts how much of it has been replaced by C++ written for this project. Why and how:
[architecture-decisions.md](architecture-decisions.md), section 1.

State of 2026-12-24, computed by `tools/port_inventory.py`:

| Module | Functions to rewrite | KB | Rewritten | Compared, no difference | Still original |
|---|---:|---:|---:|---:|---:|
| `Hooligans.exe` | 3918 | 556 | 7 | 7 | 3911 |
| `Logix.dll` | 2320 | 337 | 1 | 1 | 2319 |
| `XIIIGame.dll` | 452 | 117 | 0 | 0 | 452 |
| `XIIIConnection.dll` | 61 | 8 | 0 | 0 | 61 |
| **Together** | **6751** | **1019** | **8** | **8** | **6743** |

C library in the four files: 1306 functions, 245 KB; 17 replaced so far.

* **Functions to rewrite**: functions of the game and its engine. Many exist several times; functions with the same code that
  call the same functions count once, for the first module that has them. Not counted: the C library and small helpers of the compiler.
* **Rewritten**: every copy in every module is connected to the C++ function.
* **Compared, no difference**: original and C++ function ran from the same state at least once while a mission was played, and result and changed
  memory were equal. It is strong evidence, not a proof for inputs that never came up.

## What has been compared

| Part | Functions | Comparisons | Run |
|---|---|---:|---|
| `src/base`: growable array of the game's library | 7 kinds at 15 places | 11,437 | mission 1 to victory; same step and random number as with the original |

## Repeat it

```
scripts/tests/port_check.sh PROGRAM GAME_DIR victory EMPTY_FOLDER
tools/port_inventory.py GAME_DIR LISTS_DIR --report EMPTY_FOLDER/report --markdown
```

`LISTS_DIR` holds a function list for each module, made with a disassembler from your own files.
