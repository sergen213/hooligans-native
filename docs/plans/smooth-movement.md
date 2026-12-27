# Smooth movement of people and vehicles

**Problem.** A mission has 12 steps per second and people jump once per step, also while the city scrolls smoothly.

**Idea.** During a step the window already gets more pictures (`base::BetweenSteps`, `src/game/camera.cpp`), so far only while the view moves.
In each of them a sprite is drawn between the place of the last step and that of this one, on the clock of the smooth scrolling.

| Point | Decision |
|---|---|
| Direction | Between two known places, never ahead of the game: nobody overshoots or jumps back. The picture is up to one step (83 ms) behind the rules |
| What moves | All sprites of the layers of things and of projectiles: people with their circles and signs, vehicles, missiles |
| Rules and mouse | See the new place at once, as in the original. Only the place of drawing changes |
| New sprites, and jumps of more than 100 pixels | Drawn at the new place at once |
| More pictures | Only while something in the view moves. Scripts that stop or speed up the steps get one picture per step as before |
| Setting | `display.smooth_movement` |

**Work**
1. `src/play/motion.{h,cpp}`: places of the last step, the shift of a sprite at a part of the step.
2. `src/game/camera.cpp`: more pictures also when something moves.
3. Shadows follow the drawn place.

**Done when** a man walks in steps of a few pixels in a real window, the cost per picture is measured on the most crowded map, and the general rules hold.
