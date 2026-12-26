# Dependencies

Read from the import tables of the USA files and from this project's build files on 2026-12-23.

## What the original needs

| Module | Own modules | Windows libraries (number of imported functions) |
|---|---|---|
| `Hooligans.exe` | `XIIIGame.dll` (179), `Logix.dll` (68), `XIIIConnection.dll` (18) | KERNEL32 (66) |
| `XIIIGame.dll` | – | KERNEL32 (90), USER32 (31), WINMM (24), GDI32 (23), MPR (4), VERSION (3), ole32 (3), DSOUND (1), SHELL32 (1) |
| `Logix.dll` | `XIIIGame.dll` (3) | KERNEL32 (61) |
| `XIIIConnection.dll` | `XIIIGame.dll` (2) | WSOCK32 (22), KERNEL32 (67), USER32 (3) |

Not visible in the import tables:

- DirectDraw: `XIIIGame.dll` loads `DDRAW.DLL` at run time.
- DirectShow: created through ole32 for the films.
- The Indeo 5 video codec that DirectShow would load on Windows.
- Red Book audio: music tracks 02 to 10 of the disc, played through MCI.

The game does all of this itself (`src/platform`, `src/net`). Nothing from Windows or Wine is needed or shipped. Developer builds that run the
original for comparison bring simple versions of these functions along (`src/compare/win32`). What is still missing or
untested there is in the documents about the subsystems and in the [compatibility matrix](compatibility-matrix.md).

## What the host needs

| Library | Used by | Version required | Checked with | Licence |
|---|---|---|---|---|
| [SDL 3](https://github.com/libsdl-org/SDL) | window, input, sound, launcher | 3.2.0 | 3.4.22 | Zlib |
| [FFmpeg](https://ffmpeg.org/legal.html): libavformat, libavcodec, libavutil | `src/video`, needs the `indeo5` decoder | – | 9.1 | LGPL-2.1-or-later; many distributions ship a GPL build |
| Vulkan headers | `src/renderer` | – | 1.4.370 | Apache-2.0 or MIT |
| [Vulkan Memory Allocator](https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator) | `src/renderer` | – | 3.5.0 | MIT |
| [nlohmann/json](https://github.com/nlohmann/json) | `src/app`, `src/installer` | 3.9 | 3.12.0 | MIT |
| [OpenSSL](https://github.com/openssl/openssl) (Crypto) | `src/installer`: SHA-256 | – | 4.1.1 | Apache-2.0 |
| [zlib](https://zlib.net/) | `src/formats`, `src/installer` | – | 1.4 | Zlib |
| [libarchive](https://github.com/libarchive/libarchive) | `src/installer`: archives and disc images | – | 3.8.11 | BSD-2-Clause, some files under other BSD terms |
| [Qt 6](https://www.qt.io/): Widgets, Svg, Concurrent | launcher only | 6.5 | 6.12.1 | LGPL-3.0 or GPL-3.0 |

The Vulkan loader, OpenGL and the graphics driver come from the system and are opened at run time.

Build only: CMake 3.30, Ninja, a C++26 compiler (checked with GCC 16.2), pkg-config, Python 3, a GLSL compiler (`glslc` or
`glslang`), Qt's translation tools. Tests only: [GoogleTest](https://github.com/google/googletest) (BSD-3-Clause), Qt Test.

"Checked with" is the version on the development machine, not the lowest one that works. `scripts/install-deps.sh --check` reports
what is missing. Versions inside the AppImage are fixed in `packaging`; there FFmpeg is a small LGPL build with only what the
films need.

## Not used

| | Reason |
|---|---|
| Wine, Proton, winetricks | Goal of the project. The reference environment for comparisons is the only exception, outside the product |
| innoextract | The discs carry InstallShield cabinets |
| unshield | The installer reads the cabinets itself |
| cnc-ddraw, DDrawCompat, dxwrapper, DxWnd | Windows programs, see [external-research.md](external-research.md) |
