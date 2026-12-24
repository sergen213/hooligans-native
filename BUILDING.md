# Building

```sh
scripts/install-deps.sh          # Arch, CachyOS, Ubuntu, Debian, Fedora; --check only reports
scripts/build.sh                 # builds and tests build/linux-release
build/linux-release/src/launcher/hooligans-launcher
```

No game files are needed. Presets, options, distribution notes and what was tested: [docs/building.md](docs/building.md).

An AppImage for systems with glibc 2.38 and the C++ runtime of GCC 14, or newer, tested on Ubuntu 24.04 and
openSUSE Leap 15.6. Building it needs podman, docker or bubblewrap:

```sh
packaging/build-in-container.sh
packaging/smoke-test.sh dist/hooligans-native-linux-x86_64-*.AppImage
```

Contents, checks, licences and source code: [docs/packaging.md](docs/packaging.md).
