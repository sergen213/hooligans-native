# Editions

State of 2026-12-23, compared by SHA-256. The media are described in [media-analysis.md](media-analysis.md).

| | USA disc | European disc | RIP version |
|---|---|---|---|
| Program | original, unprotected | SafeDisc | modified (NoCD) |
| Can be run by hooligans-native | **yes** | no | no |
| Campaign levels (11) | same | same | same |
| Multiplayer levels (7) | same | same | same |
| Films (38) | complete | complete | 14 real, 24 placeholders |
| Data archives | original | original | parts blanked out |
| Music (9 tracks) | track 08 silent | complete | none |
| Manual | 163 files | 161 files | as Europe |
| Language | English | English | English |

## USA and Europe

A full installation has 250 files on the USA disc and 248 on the European one. Of the 248 common ones these differ:

- `Hooligans.exe`: the European one carries SafeDisc. Both have the same link date (2001-12-02).
- `XIIIGame.dll`: version 1.7.8.2 (USA, 2002-02-18) and 1.7.8.0 (Europe, 2001-11-06).
- `hooligans.x13`: three single bytes in 91,716,901.
- `Logos/team10.bmp`, `introlvl6.m13`, `introlvl7.m13`, `settingsHelp.txt`, `XIIIHooligans.ini`.

`Manual/Images/mlogo1.gif` and `mlogo2.gif` are only on the USA disc. `Logix.dll`, `XIIIConnection.dll`, `settings.exe`,
`resource.x13`, all levels and the other 36 films are identical.

What the three bytes in `hooligans.x13` do is not known. Whether the USA program behaves the same with European data has
not been tested.

## RIP version

- The program is the same file as in the separate NoCD archive. It is never used.
- 12 films are 29,876-byte stand-ins and 12 subtitle films are 1,440-byte ones. The 11 briefings and `intro.m13` are real;
  `outtro.m13` and `outtrotit.m13` too.
- `hooligans.x13` and `resource.x13` have their original length, but 50,818,837 and 6,667,896 of their bytes were
  replaced by zeros. Nothing else in them differs from the USA files. The first block after the start of `hooligans.x13`
  is a WAV sound, so sounds are among what is missing.
- There is no music. Foreign tools (`inject.exe`, `unpack.exe`, `startw.exe`, `Setup.bat`) are in the folder.

## Combining editions

The importer combines files only when each one is a known file of an original:

- With the program always come its libraries, data archives and logos, all from the same edition.
- Levels, films and manual pages may come from either disc.
- Music is accepted when its length fits, because checksums cannot decide (see the media analysis).

Checked with the real media: the RIP version plus the USA disc gives the files of a USA import (only the settings file,
which hooligans-native writes itself, is the other one). The European import plus the USA disc gives a complete game that
can be run, with European music and the two European films.
