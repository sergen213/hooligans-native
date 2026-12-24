# Original media

State of 2026-12-23. The files below are the user's own; none of them is in the repository. They were only read, never run.
What differs between the editions is in [edition-comparison.md](edition-comparison.md); how they are imported is in
[media-import.md](media-import.md).

## Files

| File | Bytes | SHA-256 (start) | Content |
|---|---:|---|---|
| Hooligans_Win_EN_Disc-Image-USA-Release.zip | 679,875,227 | bfcc226ef4ef4800 | CUE with 10 BIN files |
| Hooligans_Win_EN_Disc-Image-EU-Release.zip | 702,929,712 | ed3e64cfc0103ac2 | CUE with 10 BIN files |
| Hooligans_Win_EN_RIP-Version.zip | 118,999,248 | cb7c658ae685b285 | installed folder, reduced and modified |
| Hooligans_NoCD_Win_EN.zip | 435,959 | 4f32657e1d71df0e | a modified program file, nothing else |

## Discs

Both discs have one session: a MODE1/2352 data track and nine audio tracks, one file per track. The data track is an
ISO 9660 volume named HOOLIGANS with Joliet names. The primary volume has names cut to 8.3, so Joliet has to be read.

| | USA | Europe |
|---|---|---|
| Volume created | 2002-06-17 10:33 | 2002-01-15 10:22 |
| Track 01, sectors | 237,552 | 248,732 |
| Track 01, SHA-256 (start) | 89432798a8240a12 | 93624f0af16d0861 |
| Setup | InstallShield 6.31 | InstallShield 6 |
| Copy protection | none found | SafeDisc files and program sections |

Audio tracks, in frames of 1/75 s (USA / Europe):

| 02 | 03 | 04 | 05 | 06 | 07 | 08 | 09 | 10 |
|---|---|---|---|---|---|---|---|---|
| 3104 | 1704 | 998 | 2522 | 20371 | 14739 | 4501 | 13987 | 13185 / 13035 |

- Track 02 begins with a pregap of 150 frames (index 00), which is silent. The game's music starts at index 01.
- **Track 08 of the USA image is digital silence for its whole length.** The European one has sound. Whether every USA
  disc is like that, or only this dump, is unknown.
- In tracks 02, 07 and 09 the silence at the start or end shows that the USA samples lie 322 samples earlier than the
  European ones. So equal music has different checksums, and a checksum cannot decide whether a music file is genuine.

## What the disc holds

- `data1.hdr`, `data1.cab`, `data2.cab`: the InstallShield setup with programs, data, levels and logos.
- `media/`: 38 films (`.m13`), 327 MB. `Manual/`: the manual as web pages, 163 files (USA).
- Not needed: DirectX 8 (`directx.cab`, `dxnt.cab`, `bda*.cab`, `dx*`), a teaser program, setup's own files.

`data1.hdr` lists every file of an installation with its size, MD5, source and target folder, including the films and the
manual that lie loose on the disc. All 250 listed files of the USA disc and all 248 of the European one match.

## Target folders

From the file groups in `data1.hdr`, equal on both discs:

| File group | Source | Target |
|---|---|---|
| Program DLLs, Program Executable Files, Data files, Help files | cabinet | game folder |
| levels | cabinet | `level\` |
| MPlevels | cabinet | `MPlevel\` |
| logos | cabinet | `Logos\` |
| Movie | `media\` | game folder |
| Manual | `Manual\` | `Manual\` |
| SaveDir | (empty) | `save\` |
| Ini files CD, Ini files Full | cabinet | Windows folder |

The program confirms it: it opens `level\<name>` for the campaign (function 0x42bcc0), `mplevel\<name>` for multiplayer
games (function around 0x405e8b), `Logos\Team%02d.bmp` and `save\`, all below its own folder.

The two settings files differ in one line. The normal installation plays films from the disc (`Movie=CDROM`), the full
installation from the game folder (`Movie=Program`).
