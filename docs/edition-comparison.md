# Editions

State of 2026-12-26, compared by SHA-256 and byte by byte. The media are described in [media-analysis.md](media-analysis.md).

| | USA disc | European disc | RIP version |
|---|---|---|---|
| Program | original, unprotected | SafeDisc | modified (NoCD) |
| Can be played | **yes** | **yes**, with some words of ours | **yes**, the same, without sounds, music and most films |
| Campaign levels (11) | same | same | same |
| Multiplayer levels (7) | same | same | same |
| Films (38) | complete | complete | 14 real, 24 placeholders |
| Data archives | original | original | all 459 sounds blanked out |
| Music (9 tracks) | track 08 silent | complete | none |
| Manual | 163 files | 161 files | as Europe |
| Language | English | English | English |

## USA and Europe

A full installation has 250 files on the USA disc and 248 on the European one. Of the 248 common ones these differ:

- `Hooligans.exe` (not imported): the European one carries SafeDisc. Both have the same link date (2001-12-02).
- `XIIIGame.dll` (not imported): version 1.7.8.2 (USA, 2002-02-18) and 1.7.8.0 (Europe, 2001-11-06).
- `hooligans.x13`: three single bytes in 91,716,901. Each one is in a sound (`hs12select2.wav`, `tut05.wav`, `tut22.wav`), changes one
  sample by 4 or 8 and cannot be heard. No picture, text or level differs.
- `Logos/team10.bmp`, `introlvl6.m13`, `introlvl7.m13`: one byte in each.
- `XIIIHooligans.ini`: the drive settings of the original; hooligans-native writes its own.
- The music: other cuts of the same tracks, and track 08 is silent on the USA disc.

`Manual/Images/mlogo1.gif` and `mlogo2.gif` are only on the USA disc. `Logix.dll`, `XIIIConnection.dll`, `settings.exe`,
`resource.x13`, `settingsHelp.txt`, all levels and the other 36 films are identical.

So the game is the same with both. Mission 1, played from an import of each disc, ends at step 2699 with the same random number.

## Words of ours

Some texts are not in the data but in the program, and only the USA program can be read. Without them the game shows our own words
(`src/image/player_texts.cpp`):

| Where | What |
|---|---|
| I.D. page | name that comes with a team logo: TEAM 1 to TEAM 22 |
| Credits (click on HOOLIGANS in the main menu) | lines about this port |
| Riot, own match | name of a computer player |
| Loading | names of the steps |
| Mission | counters of missions 4, 6 and 10 |

The cheats have no words then, so they cannot be used. Everything else, such as buttons, orders, goals, speeches and the briefing, is in
the data archives and the same everywhere. `--supplement-installation` with a USA disc adds the texts later.

## RIP version

- The program is the same file as in the separate NoCD archive. It is never used.
- 12 films are 29,876-byte stand-ins and 12 subtitle films are 1,440-byte ones. The 11 briefings and `intro.m13` are real;
  `outtro.m13` and `outtrotit.m13` too.
- `hooligans.x13` and `resource.x13` have their original length, but 50,818,837 and 6,667,896 of their bytes were
  replaced by zeros: the content of all 343 and 116 sounds, and nothing else. The game plays silence instead. The simulation needs
  the sounds to be there: with entries that cannot be loaded it runs differently, with silent ones it runs like the original.
- There is no music. Foreign tools (`inject.exe`, `unpack.exe`, `startw.exe`, `Setup.bat`) are in the folder.

## Combining editions

The importer combines files only when each one is a known file of an original:

- Data archives, levels, logos, films and manual pages may come from either disc.
- The texts of the USA program go with every edition.
- Music is accepted when its length fits, because checksums cannot decide (see the media analysis).

Such an installation keeps the name of the edition it began with. An import that is complete changes nothing but the texts.
