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
| 6 | Germany | 2 | 19 | 100 × 49 | 22 | PASS | PASS | PASS | 12.0 | PASS, UNVERIFIED | PASS | UNVERIFIED |
| 7 | Italy | 3 of 5 | 9 | 100 × 49 | 33 | PASS | PASS | PASS | 11.8 | PASS, partly | PASS | UNVERIFIED |
| 8 | France | 1 of 3 | 9 | 75 × 36 | 10 | PASS | PASS | PASS | 11.9 | PASS, PASS | PASS | UNVERIFIED |
| 9 | Spain | 3 | 12 | 64 × 27 | 18 | PASS | PASS | PASS | 11.8 | PASS, PASS | PASS | UNVERIFIED |
| 10 | Great Britain | 2 | 7 | 90 × 45 | 20 | PASS | PASS | PASS | 11.8 | not won, partly | UNVERIFIED | UNVERIFIED |
| 11 | Germany | 2 | 11 | 53 × 24 | 18 | PASS | PASS | PASS | 12.0 | PASS, PASS | end films, credits, main menu | UNVERIFIED |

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
one before; `victory.txt` needs a new player. `scripts/tests/campaign.sh` plays missions 1 to 5 in a chain. Missions 6 to 9 and 11 were
played from a changed copy of `Profiles` in which that mission is the newest open one. No single player has gone through all of them.
Since 2026-12-24 the recordings only serve to compare rewritten functions with the original (`scripts/tests/port_check.sh`). All runs beside heavy other work:

| Script | Runs won and identical | Step and random number when won | Then |
|---|---|---|---|
| `victory.txt` | 21 of 21, up to 16 at once | 2699, 7868536 | mission 2 open |
| `victory2.txt` | 5 of 5 at once | 9282, 7590903 | mission 3 open |
| `victory3.txt` | 5 of 5 at once | 11333, 13701084 | mission 4 open |
| `victory4.txt` | 5 of 5 at once | 33003, 13150746 | mission 5 open |
| `victory5.txt` | 5 of 5 at once | 27565, 6977441 | mission 6 open |
| `victory6.txt` | 6 of 6, one after the other | 9313, 11203719 | mission 7 open |
| `victory7.txt` | 2 of 2; a third was cut off at its start | 37652, 272134 | mission 8 open |
| `victory8.txt` | 5 of 5 (4 at once, then 1) | 7402, 7968664 | mission 9 open |
| `victory9.txt` | 5 of 5 (4 at once, then 1) | 14403, 1944429 | mission 10 open |
| `victory11.txt` | 5 of 5, three at once | 4503, 10746369 | end films, credits, main menu |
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

### Mission 6 played to the end

| Run | Result |
|---|---|
| `victory6.txt` | **won** at step 9313: page 13, highest open mission 5 → 6 |

Conditions in the level file: two pubs of the opponents must be destroyed, and more than 19 men (supporters do not count) must be in the
tram (393) at the same time, counted from step 7510 on. The tram comes at steps 7500, 8820 and 10140; at step 5100 it brings 16 men, 8 of
them supporters.

The way: rob the weapon shop, which arms most of the men with level 3; take the pub in the south-west by walking in, beat two waves with
grenades from inside it and hire there; join the men who come with the tram; rob the shops at the tram stop and two pubs of the opponents.
Twelve men board the first tram and eight more the second.

### Mission 7 played to the end

| Run | Result |
|---|---|
| A leader shot, arrested, or inside the brothel when it breaks | lost: outcome 0 |
| `victory7.txt` | **won** at step 37652 with the two leaders alive: page 13, highest open mission 6 → 7 |

Conditions in the level file:

1. The bank (309) must be empty. Whoever empties it carries the money (bit 0x100 in the status of the man) and must not die or be arrested.
2. The carrier enters the brothel (716). 2160 steps later the man with the tickets comes from (200, 182) and walks in. From then on the
   mission is lost when he dies or when the brothel is destroyed (action 2). Broken open (action 1, health below 0.4) is allowed.
3. A leader (922 or 923) enters the brothel and gets the tickets.
4. Both leaders stand in sector 10, the way between the two basins with the boat, about (12, 57).

It is lost at any time with fewer than two leaders. There is no time limit.

What decides the mission:

* Only a hitman opens the bank. The hotel (706) sells him for 5000 euros; one man inside is enough to buy. He takes the money without a fight.
  When he goes back into the hotel he leaves the player's side, with the money.
* Houses and shops without an armed owner give about 4400 euros in 3600 steps, as long as the men leave when the riot police come near.
* The robbery brings 50 more riot police. While the hitman walked a long way round and waited near the hotel, they arrested the opponents in
  town: 59 → 4 in about 5000 steps. That depends on his way; in other runs 16 to 30 were left.
* When the carrier enters the brothel, 10 opponents with weapons of level 2 start at (127, 196) and 4 at (200, 80). The four want to buy a
  hitman in the hotel. In the runs with a man of the player in the hotel they bought none and stayed there.
* The weapon shop (840) sells grenades for one Hooligan for 2500 euros (250 + 750 + 1500). Three grenades and nine men with their fists killed
  6 of the 10; riot police arrested most of the rest.
* After such a fight police come into the brothel and arrest whoever is inside. So both leaders wait near the boat and one comes for the tickets later.
* Looting the weapon shop with all men at the start gives those inside weapons of level 3 for free and costs 3 to 5 men. Not used in the script.
* Men in an intact building are in the selection of the key left of 1 as well, so their pictures count when a picture in the panel is clicked.

### Mission 8 played to the end

| Run | Result |
|---|---|
| No orders at all | lost: the police arrested a leader of the opponents. Page 14, highest open mission stays 7 after CONTINUE |
| `victory8.txt` | **won** by step 7402 with all 25 men and without a fight of their own: page 13, highest open mission 7 → 8 |
| CONTINUE, quit, new process | mission 9 loads and runs |

Read in the level file and in `GameOverLevel8Trigger` (`Logix.dll` 0x10044420, every 24 steps):

* Won when no fighting man of the opponents is left. There are 42 with three leaders at the start. When fewer than four are left, two vans
  and a group on foot bring 25 more, two of them leaders.
* Lost when one of the opponents' first four leaders has been taken away by the police (he then stands at x = -6), or when no own man is
  left. A leader who dies does no harm.
* The level's own trigger sends riot police and stops the traffic at step 4371. The mission starts near step 300.

What decides the mission:

* The opponents stay on their side of the motorway until somebody comes to the foot of the bridge at (126, 60). Then all 42 march over it.
* The police beat most opponents, first the 42, then the reinforcements. Own men who stay away from the bridge are not attacked.
* Whether the police arrest a leader or beat him to death is chance, and every order changes it. Ten places for the own men were tried,
  each with one order: 3 won, 4 lost, 3 undecided at step 12000. The winning places were near (131, 113), (126, 98) and (128, 75).
* Before the police come, the motorway kills: 25 of 25 men died on it in one try, 21 of 25 in another. An order to the other side can
  lead across it instead of over the bridge.
* The owner of the shop at the petrol station (21) shot five of 13 looters; the restaurant (63) gave 1001 euros without a loss.

### Mission 9 played to the end

| Run | Result |
|---|---|
| No orders at all | lost: the first two pubs were destroyed, only one was left at step 1095. Page 14, highest open mission stays 8 after CONTINUE |
| `victory9.txt` | **won** at step 14403 with 18 men and four pubs: page 13, highest open mission 8 → 9; mission 10 loads and runs in a new process |

Conditions in the level file: won when the player owns more than two pubs (value 12) at step 14400, 20 minutes. Lost as soon as he owns fewer
than two, when his three first pubs (56, 57, 58) are all destroyed, or at step 14401 with too few. In the runs it was also lost when only
supporters were left alive. Other pubs count as well.

New opponents come every 1800 steps:

| Step | Where |
|---|---|
| 1800, 9000 | 10 at (126, 29), 5 at (-1, 76) |
| 3600, 10800 | 10 at (0, 43), 10 at (128, 52) |
| 5400, 12600 | 10 at (37, 0), 7 at (80, -1) |
| 7200 | 10 at (19, 101), 3 at (80, -1) |
| 9000 | another 20 at (81, -1) |

The groups at (-1, 76), (128, 52) and (80, -1) mostly stay where they appear.

What decides the mission:

* The 5000 euros at the start hire three Bulches, four Bikers and six Hooligans in pub 58 at once. Nobody has to be inside. A pub has
  only a few men of each kind to offer.
* The first three groups of 10 to 15 come one after the other. All men together by pub 58 beat them; split they lose.
* A destroyed pub of the opponents (307, 129) gives about 1500 euros, repairs itself in about 1000 steps and then belongs to nobody. Walking
  in takes it. The first three pubs are not repaired once they are destroyed.
* The weapon shop (50) is thrashed to 0.4, then its money is taken: about seven of the men inside get weapons of level 3 for nothing.
* The brothel (128) heals for 25 euros a man, far cheaper than new men.
* Opponents above the edge of the map, as at (80, -1), cannot be clicked.

### Mission 10: read and played, not won

Conditions in the level file:

* Won with more than 99 own men inside the stadium entrances (things 898 at (144, 14) and 347 at (177, 16)), counted together every 10
  steps. Supporters do not count. Lost when more than 149 opponents are inside.
* Lost as well when no own man is left **outside**: whoever enters leaves the player's list of men and cannot come out again. One man
  has to stay outside until the last ones enter.
* From step 200 on, eight opponents appear every 500 steps at one of the pubs 5, 10, 204, 293, 305, 314 and 1061 and walk to entrance 898.
  A pub that is destroyed or owned by the player is not used (`Logix.dll` 0x10031e90). At step 4600 a vehicle brings 8 own men and
  10 supporters to about (140, 93).

What the runs showed (one run each unless a number is given):

* With nobody inside, the opponents reach 150 between steps 11968 and 15669 (3 runs). With 13 to 22 own men inside early they got
  stuck at the crowded entrance: 75 to 147 at about step 22000 (6 runs).
* The north-west corner around (20, 21) was quiet in nearly every run. The houses 137, 75, 66, 804 and 55 there bring about 2300 euros.
* A looted pub is repaired after about 1500 to 1700 steps, then belongs to nobody and can be entered. Pub 10 and pub 1061 were taken this way.
  Pub 1061 has ten men of every kind, pub 5 only five ravers.
* Grenades of level 3 beat a standing crowd when they are thrown from the north, at (62, 20); from the south the crowd attacks.
* Best run: step 13955 with 68 men, 13 of them inside, 2841 euros and 77 opponents inside. It hired nobody after that and was stopped at
  step 25767 with 37 men inside against 96.

| Run | Result |
|---|---|
| No orders | lost at step 2807, page 14; the player file was not looked at |
| All 14 men sent into the stadium | lost as soon as nobody was outside |

### Mission 11 played to the end

| Run | Result |
|---|---|
| No orders at all, 7870 steps | nothing happens: the opponents stay at the platform, no time limit was seen |
| 22 men attack the riot police at the gate | lost: all men dead by step 2662. Page 14, highest open mission stays 10 after CONTINUE |
| `victory11.txt` | **won** at step 4503 with 17 of 26 men: page 13, then the end films, the credits and the main menu |
| Three other ways of playing the same attack | won at steps 4018, 4143 and 4366 |

Conditions in the level file, all at the same moment: the man who carries the cup (537) belongs to the player and stands at x below 12 and y
below 18, which is the street in front of the pub. It is lost when no man is left. A car is not needed.

How the cup works (`Logix.dll` 0x1001ba20): at the start a player on the platform (376) holds it. When its owner goes down or is arrested
it falls, and the next man of the player or of the opponents on one of the eight cells around takes it; policemen do not. No order is needed.

What decides the mission:

* The pub (443) belongs to nobody and is taken by walking in. It offers 17 men, and the 6000 euros at the start pay for all of them (5350).
* 26 men who take the money of the weapon shop (11, the green van) get weapons of level 3 for about nine of them, for free. The owner
  shoots four to six men meanwhile.
* The way in: a Bulch opens the gate (471) behind the police vans, then the fence (65) and the advertising boards (650) must be broken.
* The riot police hardly do anything to men who only walk past or break the fences. Attacking them brings 20 to 40 of them and is the end.
* The opponents take the cup themselves soon after the fence is broken. In two runs that were followed step by step one of the men first had
  it after 5 and after 11 beaten opponents.
* About 55 steps after that, 60 more opponents arrive in four groups at the edges of the map. Many fall on the way; the police stand between
  them and the men, and the way back cost no man in the recorded run.

After CONTINUE the end film (about 35 s, with subtitles) and the credits (about 160 s, with subtitles) play, then the main menu opens by
itself. Page 13 stays set meanwhile. Escape skips one film at a time. The highest open mission stays 10.

## 3. Open

* Dropped by the owner on 2026-12-24, because the game is being rewritten: winning mission 10, defeats in missions 4, 6, 7 and 10 with a look at
  `Profiles`, and one player from the first mission to the last.
* Four faults in the original's own code crashed the game during these runs: at `Hooligans.exe` 0x40efbb (shop panel), 0x47b554 (mission 5),
  0x44140a (mission 6) and 0x49887b with 0x499415 (mission 7). These are guarded (`src/compare/crash_guards.cpp`).
* Sounds of a map outlive its mission when the same map is loaded or restarted, and tell their end to destroyed people or to the tutorial
  (`SoundNode::on_stop`, 0x46db40). `mission::on_free` silences them first; the guard at 0x436c57 does the same in the original.
* Mission 3 asks for the speech `trlvl3-5` when the leader 195 enters sector 12 or dies. Neither the USA nor the European files have it, and the
  original then reads through a null pointer (0x40c5ab). Here the speech is skipped; guards at 0x40cfbb and 0x40c5a8 do the same in the original.
* Another fault is known and **not guarded yet**: `Logix.dll` 0x10007ed1, seen once in mission 6, when a unit acts in a building that is gone. It is
  to go away when that function (0x10007df0) is rewritten. Others may exist.
* Buttons in the panels of buildings act after a delay in real time. In a stopped game a script must wait with `stable` after them;
  changing `pace` there shifts the run by a few steps.
* Missions 1 to 3 to an end in the original, for comparison; RESTART on the statistics page.
* Event timing, pictures and sounds against the original.
* Save and load in mission 3 and in missions 5 to 11, and during events.
