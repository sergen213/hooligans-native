# Status of the rewrite

**The original program still runs inside ours.** This page counts how much of it has been replaced by C++ written for this project. Why and how:
[architecture-decisions.md](architecture-decisions.md), section 1.

State of 2026-12-24, computed by `tools/port_inventory.py`:

| Module | Functions to rewrite | KB | Rewritten | KB rewritten | Share of the code | Compared, no difference | Still original |
|---|---:|---:|---:|---:|---:|---:|---:|
| `Hooligans.exe` | 3906 | 556 | 837 | 49 | 8.9 % | 475 | 3069 |
| `Logix.dll` | 2319 | 337 | 513 | 30 | 8.9 % | 486 | 1806 |
| `XIIIGame.dll` | 443 | 117 | 20 | 1 | 0.8 % | 7 | 423 |
| `XIIIConnection.dll` | 61 | 8 | 0 | 0 | 0.0 % | 0 | 61 |
| **Together** | **6729** | **1018** | **1370** | **80** | **7.9 %** | **968** | **5359** |

C library in the four files: 1299 functions, 245 KB; 20 replaced so far.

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

| Part | What it does | Comparisons in mission 1 | Not compared yet |
|---|---|---:|---|
| `src/base` | arrays, texts, lists, tree of objects, references, class registry, loading and saving of objects, random numbers | 73,377, no difference | functions that read or write files (they cannot run twice), sorting, saving |

Beside that, with the rewritten functions in use: missions 1 to 5 end at the recorded step with the recorded random number, and a game saved at
the same step is equal to the save of the original in all 222,330 bytes except the time of saving. Each side loads the save of the other.

## Repeat it

```
scripts/tests/port_check.sh PROGRAM GAME_DIR victory EMPTY_FOLDER
scripts/tests/save_check.sh PROGRAM GAME_DIR EMPTY_FOLDER
tools/port_inventory.py GAME_DIR LISTS_DIR --report EMPTY_FOLDER/report --markdown
```

`LISTS_DIR` holds a function list for each module, made with a disassembler from your own files.
