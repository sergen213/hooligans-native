# Installation audit

An import of the USA disc, state of 2026-12-23. Hashes of the programs are in [executable-versions.md](executable-versions.md),
imports in [dependencies.md](dependencies.md), formats in [resource-formats.md](resource-formats.md).

## Files

259 files, 786,431,268 bytes, plus our `manifest.json`.

| Place | Files | Bytes | Purpose |
|---|---:|---:|---|
| `Hooligans.exe` | 1 | 1,344,512 | game and user interface |
| `XIIIGame.dll`, `Logix.dll`, `XIIIConnection.dll` | 3 | 1,276,928 | platform layer, simulation, network |
| `hooligans.x13`, `resource.x13` | 2 | 167,295,785 | sounds, graphics, texts |
| `level/` | 11 | 69,424,110 | campaign levels 1 to 11 |
| `MPlevel/` | 7 | 41,614,288 | multiplayer levels 1 to 7 |
| `Logos/` | 22 | 239,344 | team logos, 98x98 pixels, 256 colours |
| `*.m13` | 38 | 327,023,598 | films, briefings and their subtitle films |
| `music/` | 9 | 176,308,668 | the disc's audio tracks 02 to 10, made by the importer |
| `Manual/` | 163 | 1,811,425 | manual as web pages |
| `settings.exe`, `settingsHelp.txt` | 2 | 92,360 | original settings program (not used) |
| `XIIIHooligans.ini` | 1 | 250 | settings |

Every file except the music is identical to the publisher's list in `data1.hdr` (size and MD5).

## What the program expects

- **Folder:** it finds levels, logos, films and saves below the folder of `Hooligans.exe`, not below the working directory.
- **Settings:** `XIIIHooligans.ini` through the Windows profile functions with a bare name. On Windows that is the Windows
  folder, where the original setup puts it. hooligans-native keeps it with the saves.
- **Registry:** none of the four modules imports a registry function. Only the setup writes keys.
- **Disc:** with `Movie=CDROM` in the settings, films are read from a drive whose volume is called HOOLIGANS. With
  `Movie=Program` they come from the game folder. Music is always CD audio, played through MCI. The importer therefore
  stores films and music, and no disc is needed afterwards.
- **Saves:** `save\` below the game folder. hooligans-native redirects them to its own data directory.
- **Names:** the spelling of names varies (`Level3.x13`, `MpLevel5.x13`, `Hooligans.x13`), so every lookup has to ignore case.
- **Colour depth:** 16 bits per pixel by default.

## Checking an installation

    hooligans-native --verify-installation [--game-dir DIR]

compares every file with the record of the import, or with the table of known originals when there is none, and lists what
is missing. It never writes. Files that belong neither to the edition nor to the import, such as your own logos and levels,
are listed as a note (20 names, then a count) and do not change the result. What is there but was not compared, such as
saves and settings, is named too. `--inspect-media PATH` does the same kind of audit for a medium before it is imported.
