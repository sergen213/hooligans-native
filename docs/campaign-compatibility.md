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
  statistics opens (`Hooligans.exe` 0x403560). Losing all men or a condition of the level means defeat: mission 1 is
  lost with the last leader, even when other men are alive.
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
| 1 | Holland | 1 | 16 | 64 × 32 | 17 | PASS | PASS | PASS | 12.0 | PASS, PASS | PASS | PASS |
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

Missions 3 and 8 can start with invisible pieces of scenery, as in the original (`docs/save-compatibility.md`, section 5).

### Mission 1 played to the end

Two new players, normal mouse and keyboard orders only, no changed files:

| | Victory | Defeat |
|---|---|---|
| Way | two men hired in the pub; three waves to the stadium | the first 8 men with leader 1, then leader 2 alone, sent into the fight |
| Outcome value 14 | 2 → 1 with the leader and 9 men inside (the goal text asks for a leader and 10 men) | 2 → 0 when the last leader died; one man was alive |
| Page | 13, about 60 steps later | 14 |
| `Profiles` while the page is open | highest open mission 0 | 0 |
| CONTINUE | 1, written at once; mission 2 selected | 0, not written |
| New process | mission 2 open, loads, shows its goal | only mission 1; a click on town 2 does nothing |

This is what 0x42f5a0 says. New men came twice in each run (7, then 14), so a lost first
attack is not the end. F8 ends the tutorial; before that, orders were not accepted.

**Why 10 men with the leader are enough, not 11:** the level file asks its win condition (`GameOverTriggerUnitsInContainer`, thing
156 = the stadium) for 10 men and 1 leader. The test (`Logix.dll` 0x100469e0, every 24 steps) counts the player's things in the
building twice: those of the class `HLUnitLeader` and those of `HLUnitHardCore`. A leader is a `HLUnitHardCore` as well, so he counts
in both. Supporters count in neither. The goal text is only a picture; the original's own files and code decide this, not the port.

`tests/saves/scripts/victory.txt` repeats the victory. Of three runs side by side on a busy computer two won, with the same random
state at the end; the third one was lost, probably because an order came some steps later (not traced).

## 3. Open

* Playing missions 2 to 11 to victory and to defeat, and the chain from 1 to 11 with one player.
* Event timing, pictures and sounds against the original.
* Save and load in missions 2 to 11, and during events.
