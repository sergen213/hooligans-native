# Save compatibility

Reference: USA files. "Code" = read in `Hooligans.exe` or `Logix.dll` at the address given; "live" = seen in our native build;
"inferred" = a conclusion. Saves of mission 1 were exchanged with the original under
Wine in both directions and load ([reference-baseline.md](reference-baseline.md)); Windows is **UNVERIFIED**. The port has its own C++ version of the save and load code, which writes the same files; the host only stores the files.

## 1. Files

| File | Written by | Content |
|---|---|---|
| `save\SaveNNNMMM.x13` | 0x404090, called from the page SAVE (0x42ae80) | one mission in progress |
| `Profiles` (game folder, no extension) | 0x41f9e0: after a won mission, when the player changes, at the end of the program | all players with campaign progress and options |
| `XIIIHooligans.ini` | not written by the game | settings of the engine |

* `NNN` = index of the player in `Profiles`, `MMM` = first free number from 0 (0x42ae80 tries one after the other). A marked
  entry on the page SAVE is overwritten and keeps its name.
* The page LOAD shows only saves whose `NNN` is the index of the current player (0x420b50), newest first.
* **Saves and `Profiles` belong together.** With another `Profiles` the same saves belong to other players.
* `save\save0.x13` belongs to the key F3 in a mission, which loads this file without asking. Nothing writes a file of this name, so the key
  does nothing: tested, the game looks for the file and goes on. According to the code, a file renamed to it by hand would replace the running mission.
* `MMM` 990 is our quick save, 991 to 993 are the autosaves (`src/screens/quick_save.cpp`): ordinary saves with the titles `Quick save` and
  `Autosave`. A quick save has the same content as one from the page SAVE at the same step.
  Quick load also drops the orders that still wait for the next step; the page LOAD of the original keeps them, so the random numbers after
  the two can differ.
* A save that `game::check_commit` calls damaged is refused when it is opened: texts of 260 characters or more, line ends or zero bytes inside
  a text, missions outside 0 to 10, incomplete archives. The game sees only `*.x13` in the save folder, not the older `.bak` files.
* In a network match no way to save was found (`docs/multiplayer-compatibility.md`). The level name is empty there, so the check
  accepts a save without one.

## 2. Content of a save

A compound file (`docs/resource-formats.md`, section 1) with three entries.

`save`:

| Field | Form |
|---|---|
| level name, for example `Level1` | text, CR LF |
| index of the mission on the campaign page, 0 to 10 | 4 bytes, big-endian |
| title typed by the player | text, CR LF |
| map position of the screen centre, `x y` | text, CR LF |
| local time | 10 bytes: year (2), month, day, day of the week, hour, minute, second, milliseconds (2); little-endian |

`logix`: the object `CLogic` with the whole simulation: map knowledge, sectors, triggers, parties, things, people with their
plans, frame counter. `MasterMind`: the object `HBMasterMind`, the goals of the computer opponent.

* **There is no format number for saves.** The only marks are the versions in front of each object (1.6.0.6 for `CLogic`).
* **No paths and no pointers** (files: one save searched for drive letters and file names; code: things refer to each other
  by number). The level is found again by its name, so a save works with any folder but needs the same level files.
* Pictures, sounds and the map are not stored; they come from the level.
* Text is one byte per character. Title and names have no conversion.

## 3. Behaviour of the original that a save does not keep

| Point | Evidence |
|---|---|
| A fourth part, `BotList` (state of each computer-controlled party), is written but **never recorded**: 0x404090 closes the archive without calling `UpdateCompound` for it. Loading treats it as missing and builds it anew | code; live: a save has three entries |
| The random numbers are not stored, so a loaded mission runs differently from the first time | code: `Logix.dll` 0x100c42a0 is used by its number functions only; live: frame 280 had 2,825,055 before saving and 0 after loading in a new process |
| The tutorial of mission 1 does not come back after loading; its train is started instead | code 0x407060 |
| Deleting a player is meant to rename the saves of the following players, but looks for `Save%02d%02d` while saves are named `Save%03d%03d` (0x42b230). After deleting a player the saves of later players appear under the wrong one | code; not tried |
| The old file is deleted before the new one is written (0x404090 calls `RemoveFile` first) | code |

The host must not change the first four. For the last one see section 4.

## 4. Safety in this port

| Need | Where |
|---|---|
| Complete files only: temporary file, check, rename, one older generation `.bak` | `src/platform/drive.cpp`; check: `game::check_commit` |
| What is checked | `src/game/saves.cpp`: container complete, no overlapping entries, the three parts present, heading readable to the last byte, both objects start correctly. Not checked: the content of `logix`; there is no checksum to test |
| List without the game | `game::list_saves`, `game::read_profiles`; damaged files are listed with the reason |
| Backup | `game::backup_saves`: `Profiles` and all saves in a new folder with date and time |
| Import | `game::import_saves`: from a game folder, a save root or a backup. The source is only read. The present set is backed up, the new one is staged beside it and exchanged by renames; a failure puts the old one back. Damaged saves are left out and named. A source without `Profiles` is refused, because its saves would belong to nobody |
| Settings of the port | kept elsewhere; nothing is added to the original's files |

`Profiles` starts with an `XIIIList` of `HGProfileData` objects: name, club, shirt, badge, two unknown numbers, two menu colours,
**highest open mission (0 to 10)**, two volumes, three speeds, two switches, network speed, list of network addresses; the
index of the current player ends the file.

Shortening a name or removing a player replaces the entire profile list. Starting the game reuses an existing `Save` or `SAVE`
directory rather than creating a second `save` directory that would hide it from the game and backups.

## 5. Scenery missing after loading (fault of the original)

After loading, one or more pieces of scenery can be invisible: a roof tile of the station, a bench. The file is not damaged.

* Each piece of scenery starts, at random, a short idle action (number 14) of up to about 50 steps. In mission 1 about 5 % of
  them are in it at any time (13 to 19 of 294 in six saves). In the save, the record `ThingInfo` holds the action and its step
  counter (`Logix`: object + 0x32 and + 0x2d; see `docs/simulation-analysis.md`).
* Most scenery has pictures for action 0 only. In play this does no harm: the picture of action 0 stays. After loading there is no
  earlier picture, so the sprite gets none (`Hooligans.exe` 0x43fcb0), and 0x43f5c0 switches on only sprites that have one.
* When the action ends, the sprite gets its picture, but nothing switches it on. It stays invisible until it leaves the view and
  comes back.
* The level files of missions 3 and 8 contain 30 things in action 14 each, so these missions can start with such gaps.

| Evidence | Result |
|---|---|
| Same save in the original under Wine | same two gaps, roof tile and bench |
| Action 14 set back to 0 in copies of a faulty save | both gaps gone |
| Action 14 set for the two things in a clean save | both gaps appear |
| Other part of the map and back | gap gone |

## 6. Results

| Check | Result |
|---|---|
| Synthetic saves and profiles, every possible cut, import, restore, refusal (`tests/saves`) | PASS, 12 tests, GCC and Clang |
| All 20 `.x13` files of the game are recognised as "not a save" | PASS (`HGN_GAME_DIR`) |
| Save in mission 1, go on for 146 frames, load in the same process | PASS live: frame 280, 729 things, money and men as at the save |
| Load the same save in a new process (`tests/saves/scripts/save.txt`, `load.txt`), save again in a second slot | PASS live: frame 280 → 425, both files complete |
| Save during movement, fights, goals; all other missions; exchange with the original on Windows | UNVERIFIED |
