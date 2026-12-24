# Simulation

Reference: USA files. Addresses are those of the files (`Hooligans.exe` 0x400000, DLLs 0x10000000). "Live" = measured in the
native build by reading the game's memory. Presentation and pacing are described in `docs/timing-analysis.md`.

## 1. One step

The engine has one timer and does everything in its callback, in one thread:

1. `XIIIGame.dll` 0x1000d4a0 (`RunRTS`) waits until `timeGetTime` reaches the next due time, sets the next one to **now +
   period** and calls the callback. Lost time is never caught up. The period is 1000 / rate in whole numbers: 83 ms at 12.
2. `Hooligans.exe` 0x4510d0 measures the time around 0x458a40, the step of the whole program: update the current page or
   mission, draw, show the picture.
3. For a mission the update is 0x407d50:
   - ask the order exchange whether step *n* may run (0x471e30, `docs/multiplayer-compatibility.md`); alone the answer is yes.
     If no: count, after 25 refusals show "waiting", leave the rest out;
   - ask the tutorial (0x4333f0). It can hold the simulation in mission 1. It is not a network wait;
   - alone: run the computer opponents (0x436d70);
   - scroll and count the step (0x436e20), then `LogicCompute` (0x1005a490 in `Logix.dll`), then messages, music, end of mission.
4. `Logix.dll` 0x1004e440 is one simulation step: run the events that are due, then let every thing act once in the order of
   its number, remove dead things, add 1 to the frame counter. People look around only every 12th step, spread by number.

**So one picture is one step of the simulation: 12 per second.** Live: 11.8 to 12.07 steps per second in all 11 missions.
Times inside the simulation are counted in steps with 12 per second: 720 per minute for a time limit (0x100546d0), 60 steps
from the decision to the end page (0x1004d790).

## 2. Answers

| Question | Answer |
|---|---|
| Does the simulation read a clock? | No. `Logix.dll` calls `GetSystemUpTime` only around the step to measure it. `GetFrameSpeed` returns that measurement in ms (0x1005d9a0), it is not a speed setting. `GetFrame` returns the step counter (0x1005d9b0). The EXE uses the clock for the same measurement (0x4510d0) and once to seed its own random numbers (0x459520) |
| Random numbers | Two separate generators, both *s* = ((*s* + 1) · 251) mod 0x100002b. EXE (0x4595e0, state 0x546bc8): music order, tutorial and display; seeded by the clock, in a network match by the host. `Logix.dll` (0x10062ba0 and 0x10062c10, state 0x100c42a0): decides the game; starts at 0 in each process, set to 666 for network matches (0x1005a400). The exported `SetLogicRandomSeed` is empty (0x10063b20) |
| Is a mission repeatable? | Yes, with the same input in a new process. Live: three runs of mission 1 without orders had the same random state at the same frame wherever frame and state were read in one step |
| Floating point | Both programs use the x87 unit with the precision that the C library sets at start. The native host runs the same instructions, so nothing is converted. The host must not change the control word of guest threads |
| Speed setting | The slider GAMESPEED on the options page changes the length of a step from 158 to 23 ms; delivered value 83 ms ([timing-analysis.md](timing-analysis.md)). The simulation itself does not know about it |
| Can the rate change? | Yes, upwards: 0x451e90 raises the rate to the highest value asked for, and 0 returns to 12. Menu pages ask for 24 (0x42b9d0), films and animated pictures for their own rate (0x4642a0). Entering a mission returns to 12 (0x453e30). An animation with a higher rate inside a mission would speed the simulation up; none was seen |
| Pause | A menu page replaces the mission in the engine, so its update is not called at all. Live: the frame counter stops |
| Other steps outside the timer | 0x458a40 is also called directly while loading and by a few menu actions. In a mission each such call would be one extra step |

## 3. What depends on the number of pictures

Steps and pictures are the same thing in the original. Tied to them: movement, fights, computer opponents, events, animation
frames, map scrolling (a fixed distance per step, 0x436e20), messages, order of the music, blinking.

More pictures per second therefore show nothing new without extra work:

* Repeating the last picture at 60 or 240 Hz keeps the game correct. It only makes window handling and the pointer smoother.
* Running the callback more often would speed up the whole game. Never do that.
* **Smooth movement needs interpolation** between two steps: positions of people and vehicles and the map position would have to
  be taken from the last two steps and drawn in between, at the price of one step (83 ms) delay. The original draws into one
  picture during the step, so this needs either own drawing of the scene or a second pass of the original drawing code
  without its update. Neither exists.
* Cheaper parts: the pointer can be drawn by the host at full rate, and the map can be shifted smoothly between two pictures
  while scrolling, with a strip at the edge that is one step old.

## 4. Orders and people

* All player actions become order packages (`Generate…Order`, about 50 kinds) and enter through `AcceptOrder` (0x1005b690).
  Alone they run in the next step, in a match some steps later.
* Kinds of people in the level files: `HLUnitLeader`, `HLUnitRat`, `HLUnitRaver`, `HLUnitBiker`, `HLUnitBulch`, `HLUnitSupporter`
  (called hooligan in the internal table at 0x1004cf60), `HLUnitChick`, police and riot police, shop owners, drivers, passers-by.
* Path finding uses sectors with borders and corner points stored in the level (`HLSector`, `HLSectorBorder`, `HLVertex`). It is
  original code and untouched.

## 5. Reading the state

`src/game/state.h` gives tests and the overlay a read-only view. It checks bytes of both files first and returns an empty state
for other editions.

| Value | Place |
|---|---|
| menu object, current page, mission, highest open mission | [0x545fb4], + 0xee, + 0x10c, + 0x110 |
| game object: campaign, host, guest, own number, level name | [0x5450f0], + 0x558, + 0x559, + 0x55a, + 0x24, + 0x24c |
| mission page; what the engine shows | [0x5460a8]; [[0x545210] + 0x40] |
| steps since start, ms of the last step | [0x5451fc], [0x546b1c] |
| "waiting for the others" | [0x5451f0] + 0x6a |
| simulation: frame, number of things | [`Logix` 0x100c4188], + 0x19, + 0x99 |
| ms of `LogicCompute`, random state | `Logix` 0x100c418c, 0x100c42a0 |
| party *n*: money, outcome (0 lost, 1 won, 2 open), leaders, men | [[simulation + 8] + 0x14] + 4*n* → [+ 0x64] → [+ 0xc] + 4 · 1, 14, 16, 18 |

The frame counter and the outcome come from the level file and can have start values (mission 3 starts at a frame above 0 with
outcome 0; mission 8 starts near frame 300).

Other values, matched with the lines of the statistics page (table 0x4d5850): 2 frags, 3 deaths, 4 suicides, 5 buildings looted,
7 beer, 8 dope, 9 brothels, 10 money spent, 11 men in custody, 12 pubs, 13 score, 26 objects destroyed.

## 6. Not verified

Comparison with the original under Wine; long runs; missions with many people; behaviour after several hours.

### Record of a thing

`ThingInfo` (`Logix`, method table 0x1008a704) is saved in this order, numbers with the high byte first except the health: x + 0xc,
y + 0x10, z + 0x14, status + 8, direction + 0x18 (byte), health + 0x19 (float, low byte first), armour + 0x1d, number + 0x21,
owner + 0x25, picture + 0x29, step of the action + 0x2d (byte, 255 = stands still), kind of building + 0x36, action (number,
+ 0x32), ground map + 0x2e. Writing and reading: pairs of functions at places 35 to 62 of the method table, for the step
0x10057ee0/0x10057f00 and for the action 0x1005cb50/0x1005cb30. Scenery is moved on by 0x10026580: from action 0 to 14 with a
chance of 0.0015 per step, back to 0 after the last step.
