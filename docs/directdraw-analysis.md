# DirectDraw analysis

**Since 2026-12-26 the game does this itself (`src/platform`).** The files named below answer the original program in developer builds, and the game keeps the
same behaviour.

Since `src/platform` has taken the place of `XIIIGame.dll` ([platform-layer.md](platform-layer.md)) this only matters for `HGN_PORT=original`.

What `XIIIGame.dll` asks of DirectDraw, and how `src/compare/win32/ddraw.cpp` and `src/compare/win32/pixels.cpp` answer. How the game composes its
picture is described in [rendering-analysis.md](rendering-analysis.md).

## 1. Use by the engine

* A probe at start asks for several interface versions to find the installed DirectX. Afterwards the engine works with version 4.
* One flip chain: a primary surface with one back buffer, 16 bits per pixel. 800x600 is the shipped size.
* Off-screen surfaces for pictures, with colour keys for transparency.
* `Blt` and `BltFast` with source keys, colour fills, mirroring; `Lock` for drawing by the processor; `GetDC` for text.
* Films are drawn into a surface as well ([audio-analysis.md](audio-analysis.md), section 4).

## 2. Implementation

| Topic | Behaviour |
|---|---|
| Surfaces | plain memory at a fixed address; the pitch equals the width, so a lock costs nothing |
| Formats | 16 bit (5-6-5) and 32 bit. 24 bit is refused, after which the game asks for 32 |
| Flip | exchanges the memory of both surfaces, so the back buffer then holds the older picture, as with real hardware |
| Direct drawing to the primary surface | shown at once |
| Colour keys | single colours and ranges; a key given with the call wins over the key of the surface |
| Lost surfaces | cannot happen; `IsLost` and `Restore` report success |
| Vertical blank | `WaitForVerticalBlank` returns at once. The window has its own pace and never holds the simulation back |
| Display mode | never changes the user's desktop; it only sets the size of the game's picture |
| Unknown methods | return "unsupported", clean up the stack correctly and leave a warning in the log |

A blit of a surface onto itself reads each row before it is overwritten, in both directions. Tests are in `tests/win32`.

## 3. Presentation

A finished picture is copied into a small queue. A separate loop takes the newest one, uploads it when it changed, and shows it
through Vulkan or, as the fallback, OpenGL 3.3. The simulation and the window therefore run at different rates: 12 pictures per
second from the game in missions, and the rate of the display in the window.

## 4. Black screens and slow drawing elsewhere

Players report black screens and slow drawing with the original program on modern systems
([external-research.md](external-research.md)). None of the usual causes exists here: no exclusive display mode, no lost surfaces,
no reading back from video memory, and no DirectShow codec for the films. What happens under Wine is described in
`reference-baseline.md`.

## 5. Not verified

* The 32-bit mode has only been checked by tests of single functions, not by playing.
* Whether original hardware rounded colours differently when it scaled pictures.
