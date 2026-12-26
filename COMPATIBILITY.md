# Compatibility

Values: **verified** (evidence in [TEST_RESULTS.md](TEST_RESULTS.md)), **partly** (says what), **unverified**, **no**. Features are in
[docs/compatibility-matrix.md](docs/compatibility-matrix.md).

## Game editions

| Edition | recognised by `Hooligans.exe`, SHA-256 | Played | Import |
|---|---|---|---|
| USA disc, English, 1,344,512 bytes | `59688f445ef3bd9de47673c093f1ae2e0c4c684976e9b9f67c6e41c697e88a48` | partly: missions 1 to 9 and 11 won | verified |
| European disc, English, 2,327,625 bytes | `dedd406756193009a766bb19706cf35bc870fa5285583c3ce9ecab048dd07f85` | partly: mission 1 won; some words are ours | verified |
| European data, texts added from a USA disc | the USA one | unverified | verified |
| "RIP" version and NoCD file | `0c90bd036ae95291a58a96e2cf60d21e33a51129548f20ab13de58298708c005` | partly: mission 1 won; no sounds, no music, few films | RIP: reported as incomplete; the program files are never used |
| Czech, Polish, Russian, Sold Out re-release | not available | unverified | unverified |

No program file is installed; they only tell which edition it is, see [docs/executable-versions.md](docs/executable-versions.md). Differences between the discs
are in [docs/edition-comparison.md](docs/edition-comparison.md).

## Media

| Source | State |
|---|---|
| BIN/CUE set with one file per track | verified, both discs |
| ISO of the data track (no music) | verified, USA |
| ZIP | verified, both discs |
| 7z, RAR | partly: made-up files only |
| Installed copy or copied game folder | verified, also with other letter case |
| CD-ROM drive, mounted disc | unverified: no drive available |
| MDS/MDF, CCD/IMG | data without music; unverified with real images |

## Systems

| Item | Requirement | State |
|---|---|---|
| Processor | x86-64 | one machine, see [TEST_RESULTS.md](TEST_RESULTS.md) |
| Kernel | nothing special | verified on Linux 7.4 CachyOS |
| Wayland | through SDL3 | partly: private KWin sessions, one short session on a visible desktop |
| X11 | through SDL3 | partly: renderer tests passed in some runs and failed in others; the game was not run there |
| Vulkan, OpenGL 3.3 | one of them | partly: menu and mission 1 in a window |
| Desktop scale 1.25 and 1.5 | – | partly: main menu at both, mission at 1.5 with an 800x600 picture |
| NVIDIA | – | one card, GTX 1080 Ti |
| AMD, Intel | – | unverified |
| Controllers | through SDL3 | partly: simulated only |
| Steam Deck | – | unverified |
| Sound | through SDL3 | partly: PipeWire was opened in one session; nobody has reported how it sounded |
| Ubuntu 24.04 | glibc 2.38 and the C++ runtime (libstdc++) of GCC 14, or newer, for the AppImage | partly: AppImage `3a84db5` without a window, missions 1 to 3 won |
| Other distributions | – | unverified |

## Multiplayer

The original uses TCP/IP for up to 4 players. Two hosts on one computer finished search, joining and a synchronised part of a match.
Games between two computers, over a real network, and with the original on Windows are unverified. A guest needs a firewall that allows
incoming TCP connections; the host needs UDP 13013 to 13031. See [docs/multiplayer-compatibility.md](docs/multiplayer-compatibility.md).
