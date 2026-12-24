# Architecture decisions

How the original program runs on Linux, and why. Reused code and its licences are listed in
[reusable-components.md](reusable-components.md), libraries in [dependencies.md](dependencies.md).

## 1. The original modules run directly

`hooligans-native` is a 64-bit Linux program. It maps the user's own `Hooligans.exe`, `XIIIGame.dll`, `Logix.dll` and
`XIIIConnection.dll` into the lower 4 GiB of its address space and executes their 32-bit code on the processor. Every Windows
function they import is implemented by this project. Wine and Proton are not involved.

| Option | Feasible | Compatibility | Speed | Maintenance and rights | Result |
|---|---|---|---|---|---|
| Run the original code, replace Windows | yes, proven by pizza2-native | the game's own code decides everything | no translation cost | small set of functions; nothing of the game in this repository | chosen |
| Static translation to C++ or 64-bit code | large effort | every translation error changes the game | good | the output is a derived work and could not be published | rejected |
| Rewrite of the game | very large effort | rules, AI and formats would be guesses | good | years | rejected |
| Wine with wrappers | yes | known black screens and slow drawing | fair | contradicts the goal of a program without Wine | used for reference only |

Consequences:

* Only x86-64 processors work. ARM would need an emulator.
* The program depends on exact builds. Changes to the original code are made in memory, never in files, and only after the bytes at
  every place have been compared (`src/game/patch_set.h`). An unknown build is left alone.
* Only the USA program is supported. The European one is protected by SafeDisc, which this project does not remove. Editions are
  compared in [executable-versions.md](executable-versions.md).

## 2. Parts

| Directory | Task |
|---|---|
| `src/runtime` | memory of the 32-bit side, module loader, calls in both directions, threads, structured exceptions |
| `src/win32` | the Windows functions the game imports: files, windows, GDI, DirectDraw, DirectSound, CD audio, films, sockets |
| `src/game` | everything that knows this game: picture size, camera, pointer, timing, saves, state |
| `src/renderer`, `src/app` | presentation through Vulkan or OpenGL, window, input, scripts, diagnostics |
| `src/audio`, `src/video` | mixer on SDL3 audio; film decoding with FFmpeg |
| `src/installer`, `src/launcher` | import and repair without the original setup program; Qt launcher |

`src/runtime` and `src/win32` contain nothing about this game. That keeps them usable for the sibling projects.

## 3. Single decisions

* **Structured exceptions are real.** The compiler of 2001 wraps most functions in catch blocks, and catch-all blocks also see
  hardware faults. Both kinds reach the game's handler chain (`src/runtime/seh.cpp`). A fault nobody handles ends the program with
  a message and an error code.
* **`XIIIGame.dll` keeps its preferred address.** Its range is reserved at start, so addresses in logs match a disassembler.
* **Drawing stays in software.** The game composes a 16-bit picture; the graphics card only scales and shows it. Moving sprites to
  the graphics card would change the order in which the game hides units behind buildings, for a gain nobody can see at 12 pictures
  per second.
* **The main loop sleeps.** See [timing-analysis.md](timing-analysis.md).
* **Films use FFmpeg, music uses WAV files.** No Windows codec and no disc is needed after the import.
* **Saves keep the original format.** They are written to a temporary file, checked and then renamed; one older generation stays.
  See [save-compatibility.md](save-compatibility.md).
* **The settings file is the user's own.** The program copies `XIIIHooligans.ini` and replaces single values. If the installation
  has none, only the values the engine cannot do without are added.
* **Original faults stay in Classic.** A repair is optional, belongs to Enhanced, and never touches the simulation or the saves.

## 4. Remaining dependencies

SDL3, FFmpeg libraries, libarchive, zlib, OpenSSL and Qt 6 for the launcher. The AppImage brings them along; see
[packaging.md](packaging.md). The user brings the game.
