# RE-Play

RE-Play plays Resident Evil 2 inside [Parasite Eve PC](https://github.com/khasinski/parasite-eve-pc): RE2's rooms,
enemies, items, story and save screen, with Aya, in Parasite Eve's engine. It reads everything from your own
Resident Evil 2 disc. This repository contains no game data.

RE-Play is a mod. It isn't part of Parasite Eve PC, and it isn't made or approved by Capcom or Square Enix.

**State:** RE-Play is moving here from Parasite Eve PC's repository, where it was built until December 2026. It
isn't playable from this repository yet:

- The plugin builds for Linux, Windows and macOS. On Linux it runs in the game: RE2's rooms, battles, music, items
  and saves.
- It needs a build of the game that has the mod kit, which is still under review (see
  [Compatibility](#compatibility)).
- [`plugin/README.md`](plugin/README.md) lists what has been seen working and what is still to come.

## What is in it

RE-Play comes in two parts:

| Part | File | What it does |
|---|---|---|
| The add-on | `resident-evil.pemod` | Reads RE2's models, animations, sounds, rooms and more from your disc, in the game's sandbox. In `src/`, `guest/` and `sdk/` |
| The plugin | `re_play.so`, `re_play.dll` or `re_play.dylib` | Plays RE2 in the game: its rooms and doors, enemies, items, story and saves. In `plugin/` |

The add-on also has the readers for Resident Evil 1 and 3 and Dino Crisis that it started with. RE-Play itself
plays Resident Evil 2 only.

## Compatibility

The plugin needs the game's mod kit: khasinski/parasite-eve-pc pull requests #413 to #423 (K1 to K9). Until they
are merged, it's built against their integration branch, `re-play/kit-integration` on
[sirebacon/parasite-eve-pc](https://github.com/sirebacon/parasite-eve-pc). `plugin/tools/pe_kit_checkout.sh` pins
the exact commit. A release of RE-Play says which build of the game it is for. A game without the kit doesn't load
the plugin.

## Install

1. Build the game with the kit (above).
2. Take `resident-evil.pemod` and the plugin for your system from the Releases page, or build them (below).
3. Put both in the `mods` folder beside the game's settings (`pe_mods.ini`).
4. In the game, turn on F1 > Manage mods > Allow native mods, and restart the game.
5. Put your Resident Evil 2 disc image in the import folder and open F1 > Import.

`pe_mods.log`, beside the settings, says what loaded and why anything didn't.

## Build

The add-on needs [zig](https://ziglang.org). Its tests also need CMake and Python 3.

```sh
./build.sh                       # makes build/resident-evil.pemod
cmake -S . -B build/test && cmake --build build/test && ctest --test-dir build/test --output-on-failure
```

The plugin needs CMake, Python 3, a C compiler and a checkout of the game with the kit:

```sh
plugin/tools/pe_kit_checkout.sh ../pe-kit
cmake -S plugin -B build/plugin -DPE_SOURCE=../pe-kit -DCMAKE_BUILD_TYPE=Release
cmake --build build/plugin && ctest --test-dir build/plugin -LE known-failing
```

The readers' own tests on made-up files are in `tests/game/`. They are built by the game:

```sh
cmake -S ../parasite-eve-pc -B build-game -DPE_MODS=ON -DBUILD_TESTING=ON -DPE_TEST_ADDON_SOURCE=$PWD
cmake --build build-game && ctest --test-dir build-game -R '^mod-addon-'
```

## What is where

| Folder | What is in it |
|---|---|
| `src/` | the add-on's readers, one folder per game |
| `guest/addon.c` | what the game calls in the add-on, and everything it registers |
| `sdk/` | code shared with the game's importer, copied from it; its sound decoder also stops at a sound's loop end, and the plugin uses that copy |
| `plugin/` | the plugin: RE-Play's runtime, its Parasite Eve adapter, and its tests ([more](plugin/README.md)) |
| `tests/` | the add-on's tests |

## Releases

Set `VERSION`, commit, then push a tag with the same number (`git tag v0.3 && git push origin v0.3`). The `release`
workflow builds and tests the add-on and the plugin for every system, and publishes them with their SHA-256 sums,
`NOTICES.md` and `LICENSE`.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md). Bugs go in Issues, with your `pe_mods.log`.

## License and credits

RE-Play's own code is under the [MIT License](LICENSE). Some parts keep their own terms, and
[NOTICES.md](NOTICES.md) lists them:

- **sirebacon**: RE-Play, and most of the readers.
- **Chris Hasinski (khasinski)**: Parasite Eve PC, its mod host and kit, and the add-on template this started from.
- **FeverDreams420**: the imported-enemy engine RE-Play's enemy rules grew from.
- **MeganGrass**: bio2-ds, the Resident Evil 2 decompilation that RE2's data and numbers come from, used with
  permission.
- **Ted John**: biohazard-utils and BioRand (MIT), whose tables and layouts are adapted here.
- **Patrice Mandin**: the reevengi notes, consulted.
