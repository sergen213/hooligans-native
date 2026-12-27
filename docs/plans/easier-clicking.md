# Easier clicking on people

**Problem.** A person is about 14 x 28 pixels. A click must lie in the rectangle of his present picture, which changes with every step of his
walk. Reviews of 2002 called picking a single one almost impossible.

| Point | Decision |
|---|---|
| Left click beside people | Takes the nearest person whose middle is at most 16 pixels away. An exact hit always wins |
| Among several | The nearest to the pointer; at the same distance the own one, then the one in front |
| Right click | Unchanged. A click beside an enemy means "go there", and must not become an attack |
| Buildings, vehicles, panels | Win over a person who is only near |
| Seen before the click | The highlight of [health bars](health-bars.md) marks the person that the click would take |
| Moving people | With smooth movement the drawn place counts, because that is what the player aims at |
| Setting | `input.easy_selection` |

**Work**
1. A function without game types: people with their places, the pointer, the answer; with tests for ties and borders.
2. Use it in `running::click_ground` for the left button, and for the highlight.
3. Give the tutorial the same events as an exact click.

**Risk.** The original unselects everybody when the ground is clicked. Within 16 pixels of a person that is no longer possible with the setting on.

**Done when** clicks at measured distances take the right person in a script, and right clicks give the same orders as before.
