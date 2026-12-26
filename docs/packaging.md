# Packaging

| Script in `packaging/` | Purpose |
|---|---|
| `build-appimage.sh` | AppImage from this machine's libraries |
| `build-in-container.sh` | the same inside Ubuntu 24.04: **the image to hand out** |
| `smoke-test.sh` | starts an image in a clean Ubuntu 24.04 or openSUSE Leap 15.6; with `--media` the whole way from the disc to a loaded save |
| `content_gate.py` | refuses game files and anything unexpected |
| `bundle_runtime.py` | copies libraries, Qt plugins and their licence texts |
| `check_repository.py` | refuses game files, images and decompiler output among tracked and new files |
| `collect_sources.py` | packs and checks the source code of the bundled LGPL components |

Result: `dist/hooligans-native-linux-x86_64-<version>.AppImage` and `.sha256`. `<version>` is the CMake version on a release
tag, otherwise `<version>-dev.<commit>`, with `-dirty` for uncommitted changes. There is no separate portable archive:
`--appimage-extract` turns the image into an ordinary directory that starts with `squashfs-root/AppRun`.

## Contents

- `hooligans-launcher`, `hooligans-native`, menu entry, AppStream data, icon
- FFmpeg and libarchive in small builds of our own, OpenSSL's libcrypto, SDL3, Qt 6 with the Wayland, xcb and offscreen
  platforms, and what these need
- licence texts in `usr/share/licenses`; library versions in `usr/share/doc/hooligans-native/bundled-libraries.json`

No extraction program is included or looked for: the installer reads discs and cabinets itself and archives with libarchive.
Taken from the host: C and C++ runtime, GPU drivers and loaders, X11 and Wayland client libraries, audio, D-Bus, fontconfig
and freetype.

Without arguments, or with `--launcher`, the image starts the launcher. Any other first argument goes with all others
to `hooligans-native`. No library path is exported to child programs.

### FFmpeg and libarchive

`container/build-libraries.sh` builds both from pinned sources. FFmpeg has only the AVI demuxer and the decoders for Indeo 5,
uncompressed video and 16-bit PCM: three libraries, 1.7 MB together, LGPL-2.1-or-later. Distributions link theirs with dozens
of further libraries, some of them GPL. All films of both discs decode to the same bytes as with FFmpeg 9.1 of Arch,
pictures and sound. libarchive has no libxml2, ACL or encryption support; neither ZIP, 7z nor RAR needs them here.

## Which image for whom

| Build | glibc | C++ runtime | CPU | Use |
|---|---|---|---|---|
| Container | 2.38 | GCC 14 (`CXXABI_1.3.15`) | x86-64 | distribution |
| Directly on a rolling distribution | that of the system | that of the system | that of its packages | this computer |

The container build stops when a file needs more than this. Both numbers matter, because libstdc++ comes from the host:

| System | glibc, libstdc++ | Result |
|---|---|---|
| Ubuntu 24.04 | 2.39, GCC 14 | tested, see below |
| openSUSE Leap 15.6 with its updates | 2.38, GCC 15 | tested, see below |
| Ubuntu 23.10 | 2.38, GCC 13 | does not start: "version `CXXABI_1.3.15' not found" |
| Debian 13, Fedora 40 and newer | new enough by their version numbers | not tested |

`build-in-container.sh` uses podman, docker or bubblewrap, in this order. The bubblewrap path needs no daemon and no
root: it unpacks Ubuntu's base image below `build/container` and runs the same `container/setup-noble.sh`. The first run
downloads the build tools and takes several minutes, depending on the mirrors; later ones only compile.

## Content gate

It runs on the directory and again on the finished image, and stops the build when a file

- is identical to an original file (SHA-256). `original-files.sha256` holds hashes only, so CI needs no game. It covers both
  discs (images, tracks, files, unpacked cabinets), the RIP and NoCD files, the four archives they came in, and the
  `program-texts.txt` that an import makes,
- is not on the list of expected paths, or its content does not match its type (x86-64 ELF, text, project icon),
- has a game or media extension (`.x13`, `.m13`, `.iso`, `.bin`, `.cue`, `.exe`, `.dll`, `.wav`, ...), is larger than 48 MiB,
  or takes the total above 320 MiB,
- contains a 32-bit Windows program, a film, a sound file, a game archive, an InstallShield cabinet or disc sectors, whatever
  its name,
- is one of our own files and, when original media are below `.local`, contains a sample from any of them.

Limit: original data that was altered, for example compressed, *and* compiled into a program would not be recognised.
Refresh the hashes with `packaging/content_gate.py --write-hashes PATH...`.

## Clean environment test

```sh
packaging/smoke-test.sh IMAGE.AppImage
packaging/smoke-test.sh --media 'Disc (USA).cue' [--campaign] IMAGE.AppImage
packaging/smoke-test.sh --media 'Disc (USA).cue' --upgrade-from OLD.AppImage IMAGE.AppImage
packaging/smoke-test.sh --system leap-15.6 --media 'Disc (USA).cue' --campaign IMAGE.AppImage     # the oldest glibc
packaging/smoke-test.sh --media 'Disc (Europe).cue' --campaign IMAGE.AppImage
packaging/smoke-test.sh --media 'RIP.zip' --incomplete IMAGE.AppImage
```

All of them unpack a fresh system without Wine and extraction tools, Ubuntu 24.04 unless `--system` names another one, and
check its glibc version first. With bubblewrap, `build-in-container.sh` must have run once; base systems are downloaded once
and checked by SHA-256. The second command imports the disc into a home directory with spaces in its name, verifies the
installation, starts the first mission without a display, saves it, starts everything again, loads the save, and checks that
the installation and the saves were not changed. The third does the first half with an older image. The fourth repeats the
second with glibc 2.38. The European disc must do everything the USA disc does. The last one expects a message that says what is
missing, and a game that reaches its menu all the same. No import may hold an `.exe` or `.dll` file. `--campaign` also wins the first missions with the program of the
image; each must end at the recorded step with the recorded random number, which shows that the packaged build simulates
like the one the recording was made with. Pictures and logs are in `build/smoke-test`. It uses the import command; the
launcher's import dialog is tested in `tests/launcher`. No window, GPU or sound device takes part.

## Releases

`.github/workflows/appimage.yml` builds a test image for every push to `main`. `release.yml` starts only by hand, from a
tag, with a typed confirmation, and waits for approval of the `release` environment. **That environment must be created
with required reviewers in the repository settings first; without them GitHub does not ask.** It creates a draft.

The release job needs a passed CI run, a passed content gate, release notes in `docs/release-notes/<tag>.md` without a
`DRAFT` line, and a complete source archive. It stops when one of them is missing.

## Licences and source code

`bundle_runtime.py` puts into the image:

- the notice of each library, and every text in Debian's `common-licenses` that a notice refers to
- notices for code compiled into our programs (`licences/compiled-in`) and for third-party code inside Qt and SDL
- FFmpeg's configure options in `licenses/ffmpeg/configuration.txt`
- `bundled-libraries.json` with name, version, licence and origin of each library. The licence of an Ubuntu library comes
  from `component-licences.json`; a library that is not in it stops the build
- `SOURCES.md`: exact source packages of the LGPL components, a written offer, and how to replace a library

```sh
packaging/collect_sources.py IMAGE.AppImage IMAGE-sources.tar
packaging/collect_sources.py --check IMAGE.AppImage IMAGE-sources.tar
```

The first command downloads those sources (Qt, FFmpeg, GLib, the AppImage runtime with libfuse) and checks their hashes.
Publish the archive beside the image. Images built directly on Arch or Fedora are refused here, because they are for local
use. Copyright licences do not cover patents; nobody has examined that question for Indeo 5.

## Problems

| Symptom | Remedy |
|---|---|
| "Cannot mount AppImage" | Install fuse3, or set `APPIMAGE_EXTRACT_AND_RUN=1` |
| "version `GLIBC_…` or `CXXABI_…` not found" | The system is older than the table above allows, or the image was built directly on a newer system; use the container image |
