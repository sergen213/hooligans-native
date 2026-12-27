# Timing analysis

What one step of the simulation contains is described in [simulation-analysis.md](simulation-analysis.md). This document covers
where the pace comes from.

## 1. The original loop

The main loop is in `XIIIGame.dll` at 0x1000d4a0. It calls `timeGetTime` again and again until the next tick is due, then runs the
whole game in that tick: input, simulation, drawing and flip. The timer object at 0x10047de4 holds the length of a step and the
time of the next one.

* One tick is one simulation step and one picture.
* The waiting is a busy loop. It keeps one processor core fully occupied.

## 2. Measured rates

| Where | Step | Native | Original under Wine |
|---|---:|---:|---:|
| Menus and films | 41 ms | 24.39 per second | 24.39 per second |
| Missions, speed slider as delivered | 83 ms | 12.07 per second | 83 ms step, same rate |
| Missions, slider at the left end | 158 ms | 6.33 per second | 6.33 per second |
| Missions, slider at the right end | 23 ms | 38.3 per second, slider not quite at the end | 33 per second on a busy machine |

The slider GAMESPEED on the options page changes the length of a mission step. This program reads the length from the engine at every
step, so it follows the slider by itself.

The native values are counted ticks. The values under Wine were read from the memory of the running original. PCGamingWiki reports
12 pictures per second in missions on Windows XP, so this is how the game was made and not a fault of either system.

In all 11 missions the native program ran at 11.8 to 12.07 steps per second.

## 3. What this program changes

`src/game/timing.cpp` recognises the call of `timeGetTime` inside the main loop, reads when the next tick is due, and sleeps until
then. The engine sees the same clock values as before. Everything else that asks for the time gets the plain clock.

## 4. Rules

* Never call the timer more often to get more pictures. The game would run faster.
* Presentation may run at any rate; it only repeats the newest picture and moves the native pointer and the selection rectangle.
* With `display.smooth_movement` (off in Classic) sprites are drawn between the places of the last two steps, up to one step (83 ms) behind the
  rules. More pictures are drawn only when something in the view moves by a pixel. Scripts that stop or speed up the steps get one picture per step.
* With `gameplay.speed_keys` the player chooses 158, 115, 83, 44 or 23 ms per step; the slider and the profile stay as they are. In a pause the loop
  runs on, but no step of the rules is made: waiting orders are carried out with the number of the step that waits, and the layers of the map are
  only drawn (`XIIIAnimator::rests`).
* Autosave counts `MissionLevel::step`, 720 per minute, so autosaves come sooner at a higher speed. A save took 17 ms (median), 26 ms (99 %) and
  109 ms at most in 2754 saves on an NVMe disk.

## 5. Not verified

* Long sessions: whether the clock and the music stay in step for hours.
* The delay from a click to the first changed picture. By design it is up to one step, 83 ms in a mission, plus the display.
* Processor load compared with the original. No valid measurement exists yet; see [PERFORMANCE.md](../PERFORMANCE.md).
