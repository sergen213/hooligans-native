# Hooligans Native

Runs your own copy of *Hooligans: Storm Over Europe* (2002) on 64-bit Linux without Wine or Proton. The original program
runs directly on the CPU; the Windows functions it needs are replaced by native ones.

**Status: early development, not usable yet.** There is no release. The program of the USA disc starts, plays its intro film
and reaches the main menu in a test without a window. Missions, saves, sound on a real device, multiplayer and playing in a
window have not been verified. The current state of every feature is in
[docs/compatibility-matrix.md](docs/compatibility-matrix.md), test runs are in [TEST_RESULTS.md](TEST_RESULTS.md).

**No game files are included, and none can be downloaded here.** You need your own disc or disc image.

## Goals

- Import from an ISO or BIN/CUE image, a mounted disc or an installed copy, with CD music, once and for good.
- **Classic**: picture, speed and rules of 2002.
- **Enhanced**: optional improvements for modern screens that leave rules and speed alone.
- Vulkan with OpenGL as a fallback, any window size, high refresh rates.
- Original saves, campaign and LAN play.

These are goals, not features. [ROADMAP.md](ROADMAP.md) shows what is done and which proof is still missing.

## Which copy

| Edition | State |
|---|---|
| USA, English | Reference edition |
| Europe, English | Recognition planned. Its executable has SafeDisc protection, which this project does not remove |
| "RIP" and NoCD versions | Not supported: patched by third parties, films missing |
| Czech, Polish, Russian | Unverified, no copy available |

## Build

```sh
scripts/install-deps.sh
scripts/build.sh
```

Needs x86-64 Linux, CMake 3.30, a C++26 compiler, SDL3, FFmpeg, Qt 6.5 and others: [docs/dependencies.md](docs/dependencies.md).
More in [BUILDING.md](BUILDING.md). `hooligans-native --help` lists the options.

## Documentation

[Compatibility](COMPATIBILITY.md) · [Known issues](KNOWN_ISSUES.md) · [Test results](TEST_RESULTS.md) ·
[Performance](PERFORMANCE.md) · [Roadmap](ROADMAP.md) · [Changes](CHANGELOG.md) · [Contributing](CONTRIBUTING.md) ·
[Working agreement](AGENTS.md)

Research: [our repositories](docs/github-research.md) · [reusable components](docs/reusable-components.md) ·
[the game and its problems on modern systems](docs/external-research.md)

## Licence

GPL-3.0, see [LICENSE](LICENSE) and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). *Hooligans: Storm Over Europe* and its content
belong to their owners. This project is not connected with them.
