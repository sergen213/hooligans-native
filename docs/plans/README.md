# Plans

One file for each enhancement that is planned or being built. The file is deleted when the work is released; what stays true then is in the
other documents.

In this order:

| | Plan | State |
|---|---|---|
| 1 | [Smooth movement](smooth-movement.md) | built |
| 2 | [Quick save and autosave](quick-save.md) | built |
| 3 | [Health bars and highlight](health-bars.md) | built |
| 4 | [Easier clicking on people](easier-clicking.md) | built |
| 5 | [Pause and speed keys](pause-and-speed.md) | built |
| 6 | [Zoom with the mouse wheel](zoom.md) | built |
| 7 | [Names in the action menu](action-names.md) | built |

## Rules for all of them

- A setting of its own, off in Classic, on in Enhanced, and on for older settings files with the hardware pointer (`Settings::load`).
- The rules of the game stay as they are. At the same step the frame number and the random number are the same with and without the setting,
  on all 18 maps. Numbers 4 and 5 add ways to give orders; without using them the same holds.
- Classic draws the same pixels as before.
- Not installed beside the original (`HGN_PORT=check`), because it has none of this.
- What draws in a mission goes through `src/play/extras.h`, the only place that hangs into the drawing of the game.
