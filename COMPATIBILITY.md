# Compatibility

Values: **verified** (evidence in [TEST_RESULTS.md](TEST_RESULTS.md)), **unverified**, **no**. Features are in
[docs/compatibility-matrix.md](docs/compatibility-matrix.md).

## Game editions

| Edition | `Hooligans.exe`, SHA-256 | Runs | Import |
|---|---|---|---|
| USA disc, English, 1,344,512 bytes | `59688f445ef3bd9de47673c093f1ae2e0c4c684976e9b9f67c6e41c697e88a48` | to the main menu; the rest is unverified | unverified |
| European disc, English, 2,327,625 bytes | `dedd406756193009a766bb19706cf35bc870fa5285583c3ce9ecab048dd07f85` | no: SafeDisc | unverified |
| "RIP" version and NoCD file | `0c90bd036ae95291a58a96e2cf60d21e33a51129548f20ab13de58298708c005` | no: patched by third parties | no |
| Czech, Polish, Russian, Sold Out re-release | not available | unverified | unverified |

`Logix.dll` and `XIIIConnection.dll` are identical on both discs. `XIIIGame.dll` and two films (`introlvl6.m13`, `introlvl7.m13`)
differ.

## Media

| Source | State |
|---|---|
| BIN/CUE set with one file per track | unverified |
| ISO of the data track (no music) | unverified |
| Mounted or inserted disc | unverified |
| Extracted disc folder, archive, installed copy | unverified |

## Systems

| Item | Requirement | State |
|---|---|---|
| Processor | x86-64 | development machine only, see [TEST_RESULTS.md](TEST_RESULTS.md) |
| Kernel | `modify_ldt` enabled, the default of the large distributions | Linux 7.4 CachyOS: the program starts |
| Wayland, X11 | through SDL3 | unverified |
| Vulkan, OpenGL | one of them | unverified in a window |
| NVIDIA, AMD, Intel | – | unverified |
| Steam Deck | – | unverified |
| Distributions other than CachyOS | – | unverified |

## Multiplayer

The original uses TCP/IP for up to 4 players. Games between hosts, and between a host and the original on Windows, are
unverified.
