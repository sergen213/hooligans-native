# Hooligans Native

*Hooligans: Storm Over Europe* (2002) on 64-bit Linux, for owners of the game, without Wine or Proton.

**This is not a finished native port yet: the original Windows program still runs inside ours.** Its Windows functions are replaced by native
ones, and the game itself is being rewritten in C++, function by function; more than 95 % of its code is replaced. [docs/port-status.md](docs/port-status.md) says how far that is.

**Status: early version, first release 0.1.0.** You can import the disc, start the game, play missions, save and load. Missions 1 to 9
and 11 were won in tests, not all by the same player; mission 10 starts and runs, but nobody has completed it here. There was one short session on a real desktop, and nobody
has reported yet how the game sounds. Multiplayer was only tried between two programs on one computer, and only one NVIDIA card was
used. A test in a window failed after 65 minutes when the graphics driver crashed, so save often. Read [KNOWN_ISSUES.md](KNOWN_ISSUES.md) first.

## What you need

- **The USA disc** or an image of it. Only its program runs. The BIN/CUE set is best, because an ISO image has no music.
- The European disc has a protected program that is not supported. Its data can be completed with the program from a USA disc.
- "RIP" and NoCD versions are refused. Czech, Polish and Russian versions are untested.
- 64-bit Linux on an x86-64 processor, with a Vulkan or OpenGL 3.3 driver.

**No game files are included, and none can be downloaded here.**

## Install

Download the AppImage from the [releases](https://github.com/sergen213/hooligans-native/releases), make it executable and start it:

```sh
chmod +x hooligans-native-linux-x86_64-0.1.0.AppImage
./hooligans-native-linux-x86_64-0.1.0.AppImage
```

It needs glibc 2.38 or newer and the C++ runtime of GCC 14, for example Ubuntu 24.04 or a current Arch or Fedora.

## Build and start


```sh
scripts/install-deps.sh
scripts/build.sh
build/linux-release/src/launcher/hooligans-launcher
```

The launcher asks for your disc, image, archive or game folder, copies the game once, and starts it. The disc is not needed afterwards.
The same without the launcher:

```sh
cd build/linux-release/src/app
./hooligans-native --import-cue "/path/to/Hooligans (USA).cue"
./hooligans-native --skip-launcher
```

The game and your saves are kept in `~/.local/share/hooligans-native`, settings in `~/.config/hooligans-native`. `--help` lists all
options. F10 shows measurements, F11 or Alt+Enter switches full screen, F12 saves a picture. A controller can be switched on in the
launcher; its keys are in [docs/input-analysis.md](docs/input-analysis.md).

More in [BUILDING.md](BUILDING.md) and [docs/media-import.md](docs/media-import.md); making an AppImage:
[docs/packaging.md](docs/packaging.md).

## Classic and Enhanced

- **Classic**: 4:3 picture and pointer as in 2002.
- **Enhanced**: the city fills wide windows, the desktop draws the pointer, and scenery that the original loses after loading is shown.
  Menus and films stay centred.

Both keep rules, speed and saves as they are. The game draws 12 pictures per second in a mission, as the original does; a fast screen does
not change that. The slider GAMESPEED in the options of the game does, together with the speed of play.

## Documentation

[Compatibility](COMPATIBILITY.md) · [Known issues](KNOWN_ISSUES.md) · [Test results](TEST_RESULTS.md) ·
[Performance](PERFORMANCE.md) · [Roadmap](ROADMAP.md) · [Changes](CHANGELOG.md) · [Contributing](CONTRIBUTING.md) ·
[Working agreement](AGENTS.md) · [State of every feature](docs/compatibility-matrix.md)

How it works: [architecture](docs/architecture-decisions.md) · [timing](docs/timing-analysis.md) · [campaign](docs/campaign-compatibility.md) ·
[saves](docs/save-compatibility.md) · [multiplayer](docs/multiplayer-compatibility.md)

## Licence

GPL-3.0, see [LICENSE](LICENSE) and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). *Hooligans: Storm Over Europe* and its content
belong to their owners. This project is not connected with them.
