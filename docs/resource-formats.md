# Resource formats

Reference edition: USA disc. "Code" names the function that reads or writes the data, "files" means that all shipped files
were checked with our own read-only script. File names of entries are facts about the format; no content is copied here.

## 1. Compound files (`.x13`)

A flat archive, like Quake's PAK. No compression, no encryption, no checksum. Little-endian.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `PACK` |
| 4 | 4 | offset of the directory |
| 8 | 4 | size of the directory, a multiple of 64 |
| 12 | – | data of the entries, one after the other |
| directory | 64 each | name (56 bytes, NUL-terminated), offset (4), size (4) |

* Code, `XIIIGame.dll`: `OpenCompound` 0x1001a5e0, `CreateCompound` 0x1001a850, `PackCompound` 0x1001ad90,
  `CloseCompound` 0x1001aa00, `LookupCompound` 0x1001b170, `AppendCompound` 0x1001b1e0, `UpdateCompound` 0x1001b2d0.
* The directory is sorted by name without regard to case (compare function 0x1001a5a0 → 0x1001cde0) and is searched by
  halving. An unsorted directory would hide entries.
* Names are shorter than 56 characters (0x1001b1e0). Bytes after the NUL can be rubbish: 2,763 of the 2,964 names in
  `hooligans.x13` have some (files).
* **The flags exist in memory only** (object + 0x1c): 1 = opened for writing, 2 = changed, 4 = an entry is open. An entry is
  recorded by `UpdateCompound`; `AppendCompound` alone leaves no trace.
* Order of writing: header with an empty directory, data, directory, header again, close, reopen, cut to length. A file
  whose writer was stopped therefore has a directory size of 0.
* `CheckCompound` 0x1001ab00 can hide entries of `hooligans.x13` named in the settings file (`[Source] Ignore`, `Ignore1`, …).
* Files: in all 20 archives of the USA set the data has no gaps, the directory is the end of the file, no name occurs twice.

### 1.1 The archives

| Archive | Entries | Content (`#` = digits) |
|---|---|---|
| `hooligans.x13` | 2,964 | 2,265 `bmp`, 343 `wav`, 200 `a13`, 135 `g13`, 11 `q13`, `tutorial.txt`; left over from development: 5 `sfk`, 2 `dlt`, `dlm`, `ilk` |
| `resource.x13` | 10,334 | 8,336 `g13` (people `U#…`, vehicles `V#…`, objects `O#…` and so on), 971 `hgt`, 911 `bmp`, 116 `wav` |
| `level\level1` to `level11` | 944 to 2,473 | `TILE####.g13`, `Level`, `Logix`, `Map`, `MasterMind`, `ResourceSet`, `minimap.g13`, `Bot2`, `Police3` (not in level 5) |
| `mplevel\mplevel1` to `mplevel7` | 818 to 1,870 | the same without `Bot2`; level 4 also without `Police3` |

Name groups in `hooligans.x13`: `MNSLVLN#`, `MNSINF#`, `MNSINFBRF##` (campaign page), `MNO####` (goals), `trlvl#-#` (radio
messages: picture and voice), `tut#` (tutorial voice), `mn…` (menu), `if…` (in-game panel), `font…`, `mps#`, `botlogo#`.
Sizes: levels are identical in the EU and USA sets; only letter case of some file names differs.

### 1.2 Entries of a level

| Entry | Content |
|---|---|
| `Level` | text lines with CR LF: `Level`, internal title, three numbers (a colour, inferred), name of the neutral party with its position, then eight parties: name, kind (`Player`, `Bot`, `Police`, `Trigger` or empty), `x y money`. `x y` is the first map position of that party |
| `Map` | big-endian: width, height, number of pictures (2 bytes each), then one 2-byte picture number per cell. One cell is 40 by 40 pixels (0x407060 multiplies by 0x28) |
| `Logix` | object `CLogic`: the complete start state of the simulation (section 2). Written by `LogicSave`, the same function that writes saves |
| `MasterMind` | object `HBMasterMind`: list of the goals of the computer opponent |
| `Bot2`, `Police3` | object `HBBot`, 73 bytes, empty lists |
| `ResourceSet` | object `HGResourceSet`: graphics and sounds of `resource.x13` that the level needs |
| `TILE####.g13`, `minimap.g13` | ground pictures and the small map |

Loading: `Hooligans.exe` 0x404820 (reads an archive that is either a level or a save), 0x403ae0 (hands the parts to `Logix.dll`).

## 2. Objects

Everything written by the engine's class library starts the same way:

| Size | Field |
|---|---|
| 4 | `XIII` |
| 4 | version: major, minor of the engine and of the game's own class: `1.4 0.0`, `1.5 1.6`, `1.6 0.6` occur |
| 4 + n | length (big-endian) and class name |
| – | flags (4), name (length and text), two numbers (4 each); classes of `Logix.dll` leave this part out |
| – | fields of the class, numbers big-endian |

* Code: `Hooligans.exe` 0x44bc80 writes, 0x44b7a0 reads; `Logix.dll` 0x10060160 and 0x1005fdf0 are the same library again.
* `XIIIList` is a count followed by complete objects.
* Class names seen in `Logix` entries: `CLogic`, `CMap`, `HLKnowledgeMap`, `HLSector`, `HLSectorBorder`, `HLVertex`, `CPlayer`,
  `HLPlayerPolice`, `HLCustomTrigger` with `HLTriggerCondition…` and `HLTriggerAction…`, `HLThing`, `HLTBuilding`, `HLTPub`,
  `HLTCar` and other things, `HLUnit…` for people.

## 3. Other files

| Kind | Format | Checked |
|---|---|---|
| `g13` | object `XIIIGraphicNode` with a `Y13` picture: size, 16 bits per pixel, masks 5-6-5, pixels without compression | files; size and pixels checked for `TILE####` and `minimap` |
| `q13` | object `XIIISequenceList`: list of picture sequences | files, head only |
| `a13` | starts with `AI13`: transparency masks, used by `LoadAlpha` for texts in the menu | files, head only |
| `hgt` | object `HGThingResource`: description of a thing (building, vehicle, …) with links to pictures | files, head only |
| `bmp` | Windows bitmaps, 24 or 16 bits; many are pictures of texts | files |
| `wav` | PCM, 22,050 Hz, 16 bits, one channel; three files with two channels, one of them 44,100 Hz | files |
| `m13` | AVI with Indeo 5 and PCM sound (`docs/audio-analysis.md`) | files |
| `Profiles`, saves | `docs/save-compatibility.md` | files, code |

Open: meaning of the numbers in `hgt`, `q13` and `a13`. The port does not need them, the original code reads these files.
