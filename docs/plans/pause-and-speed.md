# Pause and speed keys

**Problem.** The speed is a slider on the options page, and the only pause is the menu, which hides the city.

| Point | Decision |
|---|---|
| Pause | The key Pause, or P. The city stays in view; scrolling, selecting and looking at people go on |
| Orders in a pause | Allowed. They are carried out with the first step after it |
| Speed | `+` and `-` change it in five stages between the ends of the original slider (158 to 23 ms per step), `Backspace` goes back to the player's own setting |
| Shown | One line in the message window, and "PAUSED" while it lasts |
| Not saved | The slider of the player stays as it is |
| Network games | Neither; all computers must keep the same pace |
| Setting | `gameplay.speed_keys` |

**Work**
1. Find out what a step does besides the rules (scrolling, music, panels), and run only that in a pause: `running::do_select_frame`, `mission::do_select_frame`.
2. Check that selections and orders wait in the exchange (`src/match`) and are not lost or doubled.
3. Speed through the function that the engine asks for the length of a pulse.

**Risk.** Selecting is itself an order that needs a step to be carried out. If it cannot wait, a pause shows the new circles only after it ends.

**Done when** a pause of any length leaves the same random number at the same step, orders given in it are carried out once, and the music goes on.
