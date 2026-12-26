# Program versions

hooligans-native runs none of these files and an import has none of them. The importer reads the texts of the USA program
(`program-texts.txt`, see [media-import.md](media-import.md)) and uses the hash of `Hooligans.exe` to name the edition
(`src/installer/known.cpp`). Comparisons with the original during development need the exact USA files.

| File | Edition | Bytes | SHA-256 | Use |
|---|---|---:|---|---|
| Hooligans.exe | USA | 1,344,512 | 59688f445ef3bd9de47673c093f1ae2e0c4c684976e9b9f67c6e41c697e88a48 | its texts are read; reference for comparisons |
| Hooligans.exe | Europe | 2,327,625 | dedd406756193009a766bb19706cf35bc870fa5285583c3ce9ecab048dd07f85 | SafeDisc; only the hash is computed |
| Hooligans.exe | RIP, NoCD | 1,344,512 | 0c90bd036ae95291a58a96e2cf60d21e33a51129548f20ab13de58298708c005 | modified by third parties; only the hash is computed |
| XIIIGame.dll 1.7.8.2 | USA | 332,288 | ba52abf320d5e5f62d390a54ea50fe957f2ceed26e8acbd5c0b2f13bb1fce4e9 | reference for comparisons |
| XIIIGame.dll 1.7.8.0 | Europe, RIP | 331,776 | 871d350d7c7185c42bd255b25819633bdb2c8cdb1e5c8fe4576c73596df1e815 | not used |
| Logix.dll | all | 870,912 | 594bfdf3c2458d653cc70a2dd4844118e2343644f795ded26d97430108ed9e1d | reference for comparisons |
| XIIIConnection.dll | all | 73,728 | a0a955799d888524f6b747db76cdec6639f18e2a11a4d115543f9e353775c5b0 | reference for comparisons |

All are 32-bit x86 Windows programs, linked with Visual C++ 5/6.

| File | Link date | Preferred base | Relocations | Version resource |
|---|---|---|---|---|
| Hooligans.exe | 2001-12-02 | 0x400000 | none | 1.0.0.0 |
| XIIIGame.dll (USA) | 2002-02-18 | 0x10000000 | yes | 1.7.8.2, "DirectXIII Run-time system" |
| Logix.dll | 2001-12-03 | 0x10000000 | yes | none |
| XIIIConnection.dll | 2001-11-07 | 0x10000000 | yes | none |
| settings.exe | 2001-11-07 | 0x400000 | none | none |

The European program has the additional sections `stxt774` and `stxt371` and starts in the former; the USA one starts at
0x49e550. The European disc also holds the SafeDisc driver files. We do not remove the protection and do not read what it hides.
Owners of the European disc play with its data; the texts that lie in the program are then words of hooligans-native.
