# Quick save, quick load and autosave

**Problem.** Saving in a mission goes through three pages. F3 loads a quick save that the original never writes.

| Point | Decision |
|---|---|
| Keys | F5 saves, F9 loads. F3 loads the same one. Only alone, not in network games |
| Files | Ordinary saves of the present player: `SaveNNN990.x13` for the quick save, `991` to `993` for the last three autosaves. So the pages LOAD and SAVE and the launcher show them, and the original can read them |
| Names | "Quick save", "Autosave" |
| When | Where the game handles keys, between two steps. An autosave every 5 minutes of play, not while a mission ends |
| Refused | After the mission is won or lost, and in network games |
| Feedback | One line in the message window of the mission |
| Settings | `gameplay.quick_save`, `gameplay.autosave_minutes` (0 = off) |

**Work**
1. `src/screens/quick_save.{h,cpp}`: save, load, and the clock of the autosave, on top of `session::save` and what the page LOAD does.
2. A hook for keys and steps in `src/play/running`.
3. Test with a script: save, go on, load, compare the state; load from the page LOAD; autosave without any change of the rules.

**Done when** a loaded quick save has the state of the moment of saving, a failed or missing save says so, and saving is measured to take no longer than a step.
