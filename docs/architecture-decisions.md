# Architecture decisions

What the program is today, what it is becoming, and why. Reused code and its licences are listed in
[reusable-components.md](reusable-components.md), libraries in [dependencies.md](dependencies.md).

## 1. The game is rewritten in C++ (decided 2026-12-24)

The owner wants a true Linux port: the game itself as C++ source code (`goal.md`, section 0). The finished program plays from start to
end without the original `.exe` and `.dll` files and contains no module loader, no 32-bit code and no emulated Windows or DirectX.
It reads the user's data files only and behaves like the original: rules, timing, random numbers, opponents and saves.

**Today the original program still runs.** The decision of the first version was to map the original modules into a 64-bit process, run
their code on the processor and replace the Windows functions they call. That decision is withdrawn. Its runtime stays as a tool: it
keeps the game playable while parts are missing, and it is the measure for every new function. It will not be part of the finished
program. How far the rewrite is: [port-status.md](port-status.md).

| Way | Result |
|---|---|
| Rewrite function by function inside the running original, each compared with it | chosen: always playable, every step can be proven |
| Rewrite beside the original, compare at the end | rejected: differences would show up late and could not be traced |
| Translate the machine code automatically, or clean up decompiler output | not a port; excluded by the goal |

### How a function is replaced

1. Read what the original does: machine code first, pseudocode as a help. Type information in the files gives the names of the classes and
   their inheritance.
2. Write it again as C++ that a reader can follow, with names for its data. No copied pseudocode.
3. Connect it in the module's `bindings.cpp` (`src/port/port.h`). The running game then calls the C++ function.
4. Compare. With `HGN_PORT=check` the original runs first. The memory it wrote is kept as the expected result and undone, then the C++
   function runs from the same state. Result and every changed byte must be equal; exempt are the unused stack and blocks already given
   back. A call that reaches the outside (files, sound, window) runs only once and is counted as not compared.
5. The recorded missions must still end at the same step with the same random number.

The C library inside the four files is not rewritten. Our own functions replace it, beginning with one heap for all modules, which was
needed first because each file had a private pool for small blocks.

### Order

The simulation (`Logix.dll`) and the shared library classes come first, because everything else uses them. `XIIIGame.dll`, the layer
on DirectX, is replaced: `src/platform` ([platform-layer.md](platform-layer.md)), the network library by `src/net`. When a part has no original code left, its data moves from the
32-bit layout into ordinary C++ structures. When nothing is left, `src/port`, `src/runtime` and `src/win32` are removed.

Consequences until then:

* Only x86-64 processors work.
* The program depends on exact builds. Changes to the original code are made in memory, never in files, and only after the bytes at
  every place have been compared (`src/game/patch_set.h`). An unknown build is left alone.
* Only the USA program is supported. The European one is protected by SafeDisc, which this project does not remove. The rewrite will not
  be a way around registration or disc checks: what the supported program checks stays checked. Editions are compared in
  [executable-versions.md](executable-versions.md).
* Rights in reconstructed code are for the owner to decide. Nothing is published before that.

## 2. Parts

| Directory | Task |
|---|---|
| `src/base` | rewritten: library classes shared by all parts of the game |
| `src/port` | connects rewritten functions to the running original and compares the two; temporary |
| `src/runtime` | temporary: memory of the 32-bit side, module loader, calls in both directions, threads, structured exceptions |
| `src/win32` | temporary: the Windows functions the game imports: files, windows, GDI, DirectDraw, DirectSound, CD audio, films, sockets |
| `src/game` | everything that knows this game: picture size, camera, pointer, timing, saves, state |
| `src/renderer`, `src/app` | presentation through Vulkan or OpenGL, window, input, scripts, diagnostics |
| `src/audio`, `src/video` | mixer on SDL3 audio; film decoding with FFmpeg |
| `src/installer`, `src/launcher` | import and repair without the original setup program; Qt launcher |

`src/runtime` and `src/win32` contain nothing about this game. That keeps them usable for the sibling projects.

## 3. Single decisions

* **Structured exceptions are real.** The compiler of 2001 wraps most functions in catch blocks, and catch-all blocks also see
  hardware faults. Both kinds reach the game's handler chain (`src/runtime/seh.cpp`). A fault nobody handles ends the program with
  a message and an error code.
* **`XIIIGame.dll` keeps its preferred address** when it is loaded, which only `HGN_PORT=original` does. Addresses in logs then match a
  disassembler.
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
