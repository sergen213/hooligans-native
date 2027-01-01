# Importing the original media

The code is in `src/installer`; the launcher's wizard and the command line use the same functions (`installer.h`). It needs
no external program, no mounting and no administrator rights.

## What can be imported

| Medium | Remarks |
|---|---|
| CUE sheet with one or several BIN files | also WAV and big-endian tracks, MODE1/2048 and MODE1/2352; case and old absolute paths do not matter |
| ISO image | under any name; no music, unless the audio tracks lie beside it |
| BIN file | the CUE sheet beside it is used |
| ZIP, 7z, RAR | with a disc image, a disc's files or an installed game inside; not with a password or in several parts |
| CD-ROM drive, mounted disc | music is read from the drive |
| Setup.exe, data1.cab | means the folder they lie in |
| Folder | a copied disc, an installed game, or a folder with one disc image |

    hooligans-native --inspect-media PATH
    hooligans-native --import-media PATH [--supplement PATH]... [--replace] [--game-dir PARENT]
    hooligans-native --supplement-installation PATH
    hooligans-native --verify-installation
    hooligans-native --repair-installation [PATH]

`--import-iso`, `--import-cue`, `--import-archive` and `--import-installer` only accept that kind. Exit codes are in
`src/installer/cli.h`; 8 and 9 mean that the import succeeded, but the game cannot start or parts are missing.

## How it works

1. **Recognise** by content: sector format, volume, setup header or program hash. Archives are only listed, and a few
   kilobytes of a packed image identify a known disc.
2. **Check** free space, including the room for unpacking an archive, and whether the game is already there.
3. **Extract** into `hooligans.staging-<random>` next to the destination. The setup header decides what is installed where
   and gives a checksum for every file. We install the setup's "full" variant.
   No program is installed: `Hooligans.exe`, the three libraries and `settings.exe` stay on the medium.
4. **Texts:** about 250 texts that a player sees lie in the program: names of teams, a few labels, words of the cheats,
   the credits. From the program of the USA disc, recognised by its hash, they are read as data and written to `program-texts.txt`.
   Other programs are not read; the game then shows words of ours ([edition-comparison.md](edition-comparison.md)).
5. **Music:** audio tracks become `music/trackNN.wav`, starting at index 01.
6. **Verify:** every file is flushed, read again and hashed into `manifest.json`.
7. **Commit** with one rename. Until then nothing is visible, and cancelling or an error removes everything.

An import that was killed is recognised at the next start by its unlocked staging directory and removed.

`program-texts.txt` is ASCII: a first line with the format and its version, then `ADDRESS TEXT` for each text, and a last line with their
number. Special characters are `\xHH` in code page 1252. A file that is damaged or incomplete is not used at all.

Imports of version 0.1.0 still have the program files. They stay valid; repair adds `program-texts.txt` and leaves the old files alone,
`--replace` leaves them out.

## Incomplete media

The importer compares the result with the list of a complete game. It says what is missing or only a placeholder, stores
that with the installation and never calls such an import complete. A damaged film or music track is left out and named;
damage in data or levels ends the import.

The RIP version has no sound effects, voices and music and only 14 of 38 films. It can be played; the message and the launcher say so.

`--supplement` adds missing parts from another original. Existing files are not changed, except placeholders and files that
are not original. The rules for mixing editions are in [edition-comparison.md](edition-comparison.md).

Reimport with `--replace` and repair leave saves, settings, own levels and all unknown files alone. This includes custom levels
edited after import, even when the new medium has a file of the same name. **Import again** in the launcher replaces the
selected installation, not another copy of the same edition. Changing the launcher's language or appearance keeps the choices
in the import wizard.

## Untrusted input

Media come from anywhere, so nothing in them is trusted: names must be plain relative paths, links and devices in archives
are ignored, sizes and counts are limited, every offset in ISO and InstallShield data is checked, and no program from a
medium is ever started or copied. The modified program of the RIP and NoCD versions and the protected one of the European disc are only
hashed, to recognise them.

## Measured

On the development machine (NVMe). The first, fourth and fifth on 2026-12-26, the others with version 0.1.0, which also copied the five
program files.

| Import | Files | Time | Result |
|---|---:|---:|---|
| USA, CUE | 255 | 3 s | complete |
| USA, ZIP | 259 | 6.7 s | complete, identical |
| USA, ISO with `--supplement` folder of tracks | 259 | 3.8 s | complete, identical |
| Europe, CUE | 252 | 3 s | complete, words of ours |
| RIP, folder | 243 | 2 s | incomplete: 24 films, music, sounds; words of ours |
| Europe, ZIP | 257 | 10.7 s | complete |
| RIP, ZIP with `--supplement` USA disc | 259 | 4.1 s | complete |

## Limits

- Reading a real CD-ROM drive is written but **UNVERIFIED**: no drive was available.
- MDS/MDF and CCD/IMG images give data but no music; choose a CUE sheet for that.
- Setups made with InstallShield 5 or older are refused. Czech and Polish editions were not available. They can be imported
  if they use the same setup format and are then played with words of ours; nobody has tried it.
