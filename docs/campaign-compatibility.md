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
| 2 | France | 1 | 17 | 58 × 27 | 19 | PASS | PASS | PASS | 12.0 | PASS, PASS | PASS | PASS |
| 3 | England | 2 of 3 | 15 | 75 × 37 | 32 | PASS | PASS | PASS | 12.0 | PASS, PASS | PASS | UNVERIFIED |
| 4 | England | 5 | 12 | 74 × 35 | 78 | PASS | PASS | PASS | 12.1 | PASS, UNVERIFIED | PASS | PASS |
| 5 | Holland | 3 | 16 | 58 × 29 | 26 | PASS | PASS | PASS | 12.0 | PASS, PASS | PASS | UNVERIFIED |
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

### Repeating the victories

The scripts `tests/saves/scripts/victory*.txt` play the missions to victory with normal orders. They stop the game at a step
(`stop_at`) while orders are given, so an order never arrives a step earlier or later. Each starts from the `Profiles` file of the
one before; `victory.txt` needs a new player. `scripts/tests/campaign.sh` plays all of them. All runs beside heavy other work:

| Script | Runs won and identical | Step and random number when won | Then |
|---|---|---|---|
| `victory.txt` | 21 of 21, up to 16 at once | 2699, 7868536 | mission 2 open |
| `victory2.txt` | 5 of 5 at once | 9282, 7590903 | mission 3 open |
| `victory3.txt` | 5 of 5 at once | 11333, 13701084 | mission 4 open |
| `victory4.txt` | 5 of 5 at once | 33003, 13150746 | mission 5 open |
| `victory5.txt` | 5 of 5 at once | 27565, 6977441 | mission 6 open |
| missions 1 to 3, one after the other, one player | 1 of 1, same numbers | as above | mission 4 loads and runs |

The numbers hold for the USA files at 800x600 and change when the simulation or a script changes. `victory.txt` walks 17 men into
the stadium by the southern road without attacking anybody.

### Mission 2 played to the end

Started from the `Profiles` file that the victory in mission 1 had written; normal orders only.

| Run | Result |
|---|---|
| No orders at all | lost: bots push two containers into the road, about 40 opponents wait near cell (15, 42) and destroy the bus at step 8042. After the page mission 3 is closed |
| First attempt | lost: all men dead by step 7054 |
| Second attempt | **won** at about step 9300: both camps on the way beaten one after the other, containers not moved, bus at the hotel with health 0.38. No leader was alive; this mission does not ask for one |
| CONTINUE, quit, new process | highest open mission in `Profiles` 1 → 2; mission 3 selected, loads and shows its two goals |

The attempts used normal saves of mission 2: written during play, one loaded from the main menu in a new process and again from the
menu after a defeat. Win and loss come from one test in the level's own trigger (`Logix.dll` 0x10044230, every 24 steps): won when
the bus drives in direction 1 with y below 41, lost when the bus is destroyed or no man is left. The bus is announced at step 6000
and starts at 7440.

### Mission 3 played to the end

| Run | Result |
|---|---|
| A leader driven into the police post | lost at step 1079: page 14, highest open mission stays 2 before and after CONTINUE |
| `victory3.txt` | **won** at step 11333: page 13, highest open mission 2 → 3 |

The level file sets these conditions: the opponents' pub (thing 238) must have health 0, then both leaders must be in the station
(thing 541). It is lost with the first leader. Thrashing the pub stops at health 0.4; taking its money brings it to 0. The
opponents need not be beaten.

### Mission 4 played to the end

| Run | Result |
|---|---|
| `victory4.txt` | **won** at step 33003 with 6.96 million damage: page 13, highest open mission 3 → 4 |
| Saved at step 25777, game closed, loaded in a new process | step, money, frags, score and all men as before; played on from there and **won** at step 29520: highest open mission 3 → 4 |

The level file sets these conditions, all at the same moment: score of 4 million; the petrol station (300), both sides of the villa
(80, 42) and the pub by the police station (204) destroyed; pubs 266 and 10 owned by the player. The score is 50 per euro, 50,000
per looted building and 1 million for each of the four targets (`Logix.dll` 0x100452a0), so the targets alone are enough.

What else the runs showed: a pub that belongs to nobody is taken by walking in; police squads came from about step 7400 on; owners of
some shops shoot at looters and at anybody who attacks the shop; men with explosives can throw them from inside a building.

### Mission 5 played to the end

| Run | Result |
|---|---|
| All 16 greenhouses broken, but nobody near the place where the bus stops | lost: opponents had destroyed the bus. Page 14 at step 21899, highest open mission stays 4 after CONTINUE |
| `victory5.txt` | **won** at step 27565 with 8 of 13 men: page 13, highest open mission 4 → 5 |

Conditions in the level file: more than 15 greenhouses (value 29) emptied; 720 steps later the bus (354) drives to (21, 16). From then
on one man inside the bus is enough to win, and a destroyed bus means defeat. It is also lost when no man is left.

What decides the mission:

* The open container at (106, 51) holds weapons of level 2 for eight men, three molotovs, a pistol and pills, all free. The
  button in its panel hands them out. Reaching it calls a patrol of three.
* 25 opponents stand close together at (62, 80). Molotovs and the armed men beat them with a loss of three.
* A greenhouse stops at health 0.4 when it is only thrashed; it counts after its money is taken.
* The fifth building that is opened brings a lorry with ten opponents to (77, 11). The men wait for them on the road.
* A Bulch pushes the fence at (10, 90) aside; behind it the brothel heals selected men for 25 euros each.
* The last greenhouse calls 9 and later 8 more opponents, so one man breaks it while the others already stand at the bus stop.

## 3. Open

* Playing missions 6 to 11 to victory; missions 4 and 6 to 11 to defeat, with a look at `Profiles`.
* Mission 6 was played with normal orders, without a victory. Read in the level file: two pubs of the opponents must be destroyed, and
  more than 19 men (supporters do not count) must be in the tram (393) at the same time, counted from step 7510 on. The tram comes at
  steps 7500, 8820 and 10140; at step 5100 it brings 16 men, 8 of them supporters. Best run: step 3945 with 7 men, 55 opponents
  beaten, about 3100 euros and no pub destroyed. What helped: fireworks thrown from inside the weapon shop, then looting the
  damaged shop, which gave most of the men weapons of level 3.
* The game can crash in its own code: in mission 5 at `Hooligans.exe` 0x47b554, in 2 of 4 replays of the same orders, and in mission 6
  at 0x44140a, in 4 of 4.
* Buttons in the panels of buildings act after a delay in real time. In a stopped game a script must wait with `stable` after them;
  changing `pace` there shifts the run by a few steps.
* Missions 1 to 3 to an end in the original, for comparison; RESTART on the statistics page.
* Event timing, pictures and sounds against the original.
* Save and load in mission 3 and in missions 5 to 11, and during events.
