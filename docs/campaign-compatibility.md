# Campaign

Reference: USA files. The EU levels are the same files. "Live" = seen in the native build, headless, 800x600.

## 1. How it works

* 11 missions, numbered 0 to 10 in the program and shown as level 1 to 11. A table in `Hooligans.exe` (0x4d55c8, 36 bytes per
  mission) names the place on the map of Europe, the level file, the films and the pictures of title and text.
* Progress is one number per player: the highest open mission (`Profiles`, `docs/save-compatibility.md`). Every open
  mission can be chosen again on the page SEASON; the newest one is selected.
* Start: SEASON → choose a town → RUMBLE → briefing page (`BRFlvlN` film, pictures of the text) → RUMBLE → `introlvlN` with
  subtitles `subtitlvlN` → mission. Films can be skipped with Escape (0x42bcc0).
* The level brings its own events (`HLCustomTrigger` in the entry `Logix`): conditions such as men in an area, state of a
  thing, a fight, money; actions such as goals, new units, messages, victory.
* Goals: pictures `MNOmmgg` per mission. An action of the level switches each one to open or done; the Escape page
  shows them (0x42f9c0).
* End: outcome value 14 of the player becomes 1 or 0 (`Logix.dll` 0x1004d790), 60 steps later the page "won" or "lost" with
  statistics opens (`Hooligans.exe` 0x403560). Losing all men or a condition of the level means defeat.
* **Next mission**: only when the statistics page is left, and only if the outcome is 1: highest open mission = this one + 1,
  `Profiles` is written, the next mission is selected (0x42f5a0). After mission 11 the films `outtro` and `outtrotit`
  and the credits follow and nothing more opens (0x42e080).
* RESTART, in the mission (0x42c350) or on the statistics page, loads the level file again, not a save. After a victory it
  opens the next mission as well.

Consequence for the port: if the program is killed on the statistics page, the progress is lost, as in the original.

## 2. Matrix

Town and title are what the campaign page shows; both are pictures in English only. All needed resources (level file, two
or three briefing pictures, title, text, goals, briefing film, intro, subtitles) exist for every mission in both editions.

| # | Place | Goals | Radio messages | Cells | Events | Loads | Briefing | Goals shown | Steps/s | Victory, defeat | Next opens | Save, load |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | Holland | 1 | 16 | 64 × 32 | 17 | PASS | PASS | PASS | 12.0 | UNVERIFIED | UNVERIFIED | PASS |
| 2 | France | 1 | 17 | 58 × 27 | 19 | PASS | PASS | PASS | 12.0 | UNVERIFIED | UNVERIFIED | UNVERIFIED |
| 3 | England | 2 of 3 | 15 | 75 × 37 | 32 | PASS | PASS | PASS | 12.0 | UNVERIFIED | UNVERIFIED | UNVERIFIED |
| 4 | England | 5 | 12 | 74 × 35 | 78 | PASS | PASS | PASS | 12.1 | UNVERIFIED | UNVERIFIED | UNVERIFIED |
| 5 | Holland | 3 | 16 | 58 × 29 | 26 | PASS | PASS | PASS | 12.0 | UNVERIFIED | UNVERIFIED | UNVERIFIED |
| 6 | Germany | 2 | 19 | 100 × 49 | 22 | PASS | PASS | PASS | 12.0 | UNVERIFIED | UNVERIFIED | UNVERIFIED |
| 7 | Italy | 3 of 5 | 9 | 100 × 49 | 33 | PASS | PASS | PASS | 11.8 | UNVERIFIED | UNVERIFIED | UNVERIFIED |
| 8 | France | 1 of 3 | 9 | 75 × 36 | 10 | PASS | PASS | PASS | 11.9 | UNVERIFIED | UNVERIFIED | UNVERIFIED |
| 9 | Spain | 3 | 12 | 64 × 27 | 18 | PASS | PASS | PASS | 11.8 | UNVERIFIED | UNVERIFIED | UNVERIFIED |
| 10 | Great Britain | 2 | 7 | 90 × 45 | 20 | PASS | PASS | PASS | 11.8 | UNVERIFIED | UNVERIFIED | UNVERIFIED |
| 11 | Germany | 2 | 11 | 53 × 24 | 18 | PASS | PASS | PASS | 12.0 | UNVERIFIED | end film | UNVERIFIED |

"Loads" = the mission ran for about 20 s without orders: map, people, vehicles, panel and small map were there, no crash. All
missions were opened with a changed copy of `Profiles` in a test folder. That proves loading, not that the campaign can be
played through. "Goals" = shown at the start, of the pictures in the files; the rest appears
later. "Radio messages" = pictures in the files.

Script: `tests/saves/scripts/mission.txt`.

## 3. Open

* Playing each mission to victory (the victory page itself was seen after a network match) and to defeat with normal orders, and the chain from 1 to 11 with one profile.
* Event timing, pictures and sounds against the original.
* Save and load in missions 2 to 11, and during events.
