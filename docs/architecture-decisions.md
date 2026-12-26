# Architecture decisions

What the program is today, what it is becoming, and why. Reused code and its licences are listed in
[reusable-components.md](reusable-components.md), libraries in [dependencies.md](dependencies.md).

## 1. The game is C++ (decided 2026-12-24, reached 2026-12-26)

The owner wanted a true Linux port: the game itself as C++ source code (`goal.md`, section 0). The program plays from start to end without
the original `.exe` and `.dll` files. It contains no module loader, no 32-bit code and no emulated Windows or DirectX. It reads the user's
data files only and behaves like the original: rules, timing, random numbers, opponents and saves.

The first version mapped the original modules into a 64-bit process, ran their code on the processor and replaced the Windows functions they
called. Every function was then rewritten inside the running original and compared with it. That tool still exists for developers
(`src/compare`, only with `cmake -DHGN_COMPARE=ON`) and is the measure for every change. The game does not contain it.

| Way | Result |
|---|---|
| Rewrite function by function inside the running original, each compared with it | chosen: always playable, every step can be proven |
| Rewrite beside the original, compare at the end | rejected: differences would show up late and could not be traced |
| Translate the machine code automatically, or clean up decompiler output | not a port; excluded by the goal |

### What the objects of the game still have from 2002

* **Layout.** Objects have the members of the original in its order, and pointers inside of them have 32 bits. Saved games and network messages
  are these objects, so this keeps them compatible. The memory of the game therefore lies below 4 GiB (`src/runtime/memory.cpp`); everything
  else in the process is ordinary 64-bit memory.
* **Tables of functions.** The game finds virtual functions, handlers and classes through tables of 32-bit words. `src/image` builds these tables
  from descriptions in C++ at the start, at the addresses they had in the original. Such a word leads to a cell with the number of a C++
  function, and a call looks up its pointer (`src/runtime/thread.cpp`). No memory of the game is executable; a test checks that.
* **Names by address.** `bindings.cpp` in each part says which C++ function stands for which address of the original. Machine code of the
  original decides what a function has to do, so the addresses are also the way back to the proof.

### How a function is compared

1. Read what the original does: machine code first, pseudocode as a help. Type information in the files gives the names of the classes and
   their inheritance.
2. Write it as C++ that a reader can follow, with names for its data. No copied pseudocode.
3. Connect it in the part's `bindings.cpp` (`src/port/port.h`).
4. Compare. In a developer build with `HGN_PORT=check` the original runs first. The memory it wrote is kept as the expected result and undone,
   then the C++ function runs from the same state. Result and every changed byte must be equal; exempt are the unused stack and blocks already
   given back. A call that reaches the outside (files, sound, window) runs only once and is counted as not compared.
5. The recorded missions must end at the same step with the same random number.

The C library inside the four files is not rewritten. Our own functions replace it.

Consequences:

* Only x86-64 Linux has been tried. Nothing in the game needs that processor any more, except the 32-bit addresses.
* The comparison depends on exact builds. Changes to the original code are made in memory, never in files, and only after the bytes at
  every place have been compared (`src/compare/patch_set.h`). An unknown build is left alone.
* The game is played from the data of any edition; no program file is installed. The USA program, which is the measure, asks for no
  registration and no disc. The European one is protected by SafeDisc: it is neither run nor read, and the game shows some words of ours
  ([edition-comparison.md](edition-comparison.md)). Comparisons with the original need the USA program.

## 2. Parts

| Directory | Task |
|---|---|
| `src/base`, `src/ui` | library classes shared by all parts of the game; controls, fonts, effects |
| `src/logic`, `src/triggers`, `src/opponents` | rules, events of the missions, computer opponents |
| `src/screens`, `src/play`, `src/match`, `src/net` | menu, a mission on the screen, matches in the network |
| `src/platform` | the layer to the system: pictures, sound, music, films, files, input, main loop ([platform-layer.md](platform-layer.md)) |
| `src/runtime`, `src/image`, `src/port` | memory below 4 GiB, threads and calls by number; tables of classes; which function belongs to which number |
| `src/game` | settings of ours: picture size, camera, pointer, pace, saves, state for scripts |
| `src/renderer`, `src/app` | presentation through Vulkan or OpenGL, window, input, scripts, diagnostics |
| `src/audio`, `src/video` | mixer on SDL3 audio; film decoding with FFmpeg |
| `src/installer`, `src/launcher` | import and repair without the original setup program; Qt launcher |
| `src/compare` | developers only: runs the original program and compares. Loader, 32-bit code segment, Windows functions |

## 3. Single decisions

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
