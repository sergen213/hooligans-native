# Contributing

- Read [AGENTS.md](AGENTS.md): layout, conventions, hard rules.
- **Never add game files**, art, sound or text from the game, decompiler output, or anything derived from them, also not in
  issues. Describe formats and addresses in your own words. `packaging/check_repository.py` checks tracked files.
- Do not post links to game downloads, cracks or tools that remove copy protection.
- Do not copy code from projects without a licence. Record origin and licence of reused code in
  [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
- Say how you know something: address and bytes, measurement, or "hypothesis".
- Behaviour that differs from the original belongs behind an option that the Classic profile leaves off.

Before a pull request:

```sh
scripts/build.sh
scripts/build.sh --clang
packaging/check_repository.py
```

Tests use synthetic data. A test that needs the game or a GPU skips itself without them, and a skipped test is never reported as
passed.

After a change of the renderer, also run its tests with Mesa's software renderer, whatever your card is. The drivers have faults of their own:

```sh
HGN_TEST_SOFTWARE_GPU=1 LIBGL_ALWAYS_SOFTWARE=1 ctest --test-dir build/linux-release -R renderer
```

For a bug report, give the distribution, kernel, GPU and driver, the version from `hooligans-native --version`, the edition of your
disc, and the log from `~/.local/state/hooligans-native/logs`. Say whether the original does the same, if you know.
