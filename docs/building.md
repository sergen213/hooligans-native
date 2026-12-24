# Building

No game files are needed to build or to run the tests.

## Quick start

```sh
scripts/install-deps.sh          # shows what is missing, then installs it; --check only reports
scripts/build.sh                 # configure, build and test the linux-release preset
```

`scripts/build.sh --clang` uses Clang, `--preset linux-asan` and the other presets build diagnostic versions,
`--no-test` skips the tests. The same by hand:

```sh
cmake --preset linux-release
cmake --build --preset linux-release
ctest --preset linux-release --output-on-failure
```

| Preset | Use |
|---|---|
| `linux-release`, `linux-debug`, `linux-relwithdebinfo` | ordinary builds |
| `linux-asan`, `linux-ubsan` | sanitizers; undefined behaviour ends the program, so tests notice it |
| `linux-tsan` | thread sanitizer. Not tried with code that runs the guest |
| `linux-profile` | optimised, with frame pointers for `perf` |

CMake options: `HGN_BUILD_TESTS` (on), `HGN_BUILD_LAUNCHER` (on, needs Qt), `HGN_WERROR` (off).

## Requirements

Linux on x86-64, CMake 3.30, Ninja, and a compiler with C++26 mode: GCC 14 or newer, or Clang. Libraries and licences:
[dependencies.md](dependencies.md).

| System | Notes |
|---|---|
| Arch, CachyOS | Everything is packaged |
| Ubuntu 24.04 | Qt 6.4 is too old for the launcher (6.5): build with `scripts/build.sh -- -DHGN_BUILD_LAUNCHER=OFF`, or everything with `packaging/build-in-container.sh`. g++-14 is a separate package. CMake is too old and SDL3 is missing: the script installs CMake 4.4.6 and builds SDL 3.4.18 in `build/deps` |
| Debian 13 | Everything is packaged |
| Fedora | Everything is packaged. Fedora's own `ffmpeg-free` contains the Indeo 5 decoder |

The films need FFmpeg's `indeo5` decoder: `ffmpeg -decoders | grep indeo5` shows whether a system has it. Without it the
program builds and the films are missing.

Downloads are pinned and checked by SHA-256. `scripts/build.sh` finds `build/deps` by itself; for plain CMake add
`-DCMAKE_PREFIX_PATH=$PWD/build/deps`. An ordinary build uses no network.

**What was tested:** `--check` and `--dry-run` on CachyOS, and the check mode for all three families against stand-ins for
the package managers (`packaging/tests/test_scripts.py`). FFmpeg and libarchive package names were compared with the package
indexes of Ubuntu 24.04, Debian 13 and Fedora. The script has not installed anything on those systems.

## Install

```sh
cmake --install build/linux-release --prefix ~/.local
```

installs both programs, the menu entry, the icon and the licences. For a file to pass on, see [packaging.md](packaging.md).
