# Health bars and highlight

**Problem.** People are small, and only the own selected ones show their health, in the colour of their circle.

| Point | Decision |
|---|---|
| Under the mouse | An outline of one pixel around the person or vehicle that a click would take: green for the own, red for other players, white for nobody's. A bar with the health above it |
| All | While Tab is held, a bar above everybody in the view |
| Bar | 16 x 3 pixels with a dark rim, green over yellow to red |
| Not shown | For the dead, people inside something, buildings and scenery |
| Fair | The original shows the health of a foreign person after a click, so nothing new is revealed |
| Setting | `display.health_bars` |

**Work**
1. `src/play/health.{h,cpp}`: the outline right after the sprite, so that what stands in front covers it; the bars after all things.
2. Tests of the bar and the outline with small pictures, at the borders of the view, too.

**Done when** the marked person is the one that the click takes, and the general rules hold.
