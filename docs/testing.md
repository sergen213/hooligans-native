# Testing

```sh
ctest --preset linux-release                     # everything that needs no game
HGN_GAME_DIR=/path/to/game ctest --preset linux-release     # also the tests with your own copy
```

`tests/CMakeLists.txt` picks up every folder below `tests` that has a `CMakeLists.txt`. Tests use fixtures made here; tests that
need the game or a GPU report "skipped" without them. Nothing opens a window or plays a sound on your desktop.

| Folder | Covers |
|---|---|
| `runtime` | calls by number, threads, temporary objects, reports of faults, "nothing is executable"; in a developer build also the 32-bit side of the comparison |
| `win32` | developer build: blits against a simple model: colour keys, clipping, mirrors, scaling, overlap, pixel formats |
| `video` | films: size, speed, colours, jumps, sound, damaged and cut-off files. The AVI files are made in the test; with `HGN_GAME_DIR` every film of the game |
| `packaging/tests` | content gate with planted files, repository check, source archive, script options, dependency check on three package managers |

Tests that run beside the original, or check the tool for that, are only built with `cmake -DHGN_COMPARE=ON`: scripts/build.sh -- -DHGN_COMPARE=ON.
`tests/runtime/seh_guest.S` is 32-bit code written for these tests. The other folders describe themselves.

## Sanitizers

`scripts/build.sh --preset linux-asan` and `linux-ubsan`. UBSan stops at the first finding. Its alignment check is off: the
objects of the game keep their layout of 2002, where 64-bit values lie at 4 bytes, which x86-64 allows.

## Headless desktop

`scripts/headless.sh` gives any program a private desktop: `kwin_wayland --virtual` with its own Xwayland, D-Bus session
and `XDG_RUNTIME_DIR`. `--size` is in pixels, `--scale` is the desktop scale. The exit status is the command's own, 77 if no
session could be started (CTest: skipped). `scripts/headless.sh shot out.png` inside a session takes a picture.

`hooligans-native --headless --script FILE --output DIR` needs no desktop at all: it runs the game, replays input and saves the
game's exact pictures. The commands are listed in `src/app/script.h`.

## Real input

```sh
scripts/headless.sh --size 2560x1080 --scale 1.5 scripts/tests/real-input.sh BUILD_DIR GAME_DIR 1.5 2560 1080
```

moves a real pointer in the compositor to 36 points of the main menu, including all edges, and compares the positions that the
program received. Checked at 1920x1200 with scale 1 and at 2560x1080 with scale 1.5.

## The finished image

`packaging/smoke-test.sh`, see [packaging.md](packaging.md).
