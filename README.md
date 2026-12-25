# RE-Play

RE-Play plays Resident Evil 2 inside [Parasite Eve PC](https://github.com/khasinski/parasite-eve-pc): RE2's rooms,
enemies, items, story and save screen, with Aya, in Parasite Eve's engine. It reads everything from your own
Resident Evil 2 disc. This repository contains no game data.

RE-Play is a mod. It isn't part of Parasite Eve PC, and it isn't made or approved by Capcom or Square Enix.

## Install

You need [Parasite Eve PC](https://github.com/khasinski/parasite-eve-pc), **0.18 or newer**, and your own
Resident Evil 2 PlayStation disc image (a `.cue` with its `.bin`).

1. Download the zip for your system from [Releases](https://github.com/sirebacon/re-play/releases) and unpack it. On
   Linux, take the one for the same processor as your game: `linux` for x86-64, `linux-arm64` for arm64.
2. Close the game and run the installer: `Install RE-Play.cmd` on Windows, `Install RE-Play.command` on macOS, or
   `sh install.sh` on Linux. It asks where the game and your disc image are, and puts everything in place.
3. Start the game, open **F1 > Import** and wait for the scan to finish.
4. Load a save or start a game, then **F1 > Play imported games > Start**.

If RE-Play isn't there, see [When it doesn't show up](#when-it-doesnt-show-up).

**State:** RE2's rooms, battles, music, items and saves have been played on Linux (x86-64). The Linux arm64 and
macOS versions are built and tested automatically and the Windows one is only built; none of the three has been
played yet. [`plugin/README.md`](plugin/README.md) lists what has been seen working and what is still to come.

## What is in it

RE-Play comes in two parts:

| Part | File | What it does |
|---|---|---|
| The add-on | `resident-evil.pemod` | Reads RE2's models, animations, sounds, rooms and more from your disc, in the game's sandbox. In `src/`, `guest/` and `sdk/` |
| The plugin | `re_play.so`, `re_play.dll` or `re_play.dylib` | Plays RE2 in the game: its rooms and doors, enemies, items, story and saves. In `plugin/` |

The add-on also has the readers for Resident Evil 1 and 3 and Dino Crisis that it started with. RE-Play itself
plays Resident Evil 2 only.

## Compatibility

The plugin needs the game's mod kit, which Parasite Eve PC has since 0.18 (khasinski/parasite-eve-pc#426).
`plugin/tools/pe_kit_checkout.sh` pins the exact commit it is built against: 0.18 and two later changes that 0.18
players go without ([what works on 0.18](plugin/README.md#what-works-on-parasite-eve-pc-018)). A game without the
kit doesn't load the plugin, and the installer says so.

## Installing by hand

1. Find the game's settings folder, the one with `pe_mods.ini`:
   - a portable game, with a `userdata` folder or `portable.txt` beside its program: that `userdata` folder
   - Windows: `%APPDATA%\Parasite Eve`
   - macOS: `~/Library/Application Support/Parasite Eve`
   - Linux: `~/.config/parasite-eve`
2. Put **both** `resident-evil.pemod` and the plugin (`re_play.dll`, `.so` or `.dylib`) in its `mods` folder. Both
   Linux plugins are called `re_play.so`: use the one for your game's processor.
3. In F1 > Manage mods, turn on **All mods** and **Allow native mods**, and restart the game.
4. In F1 > Import, choose **Add a folder** and pick your disc image's folder.

### When it doesn't show up

Look at `pe_mods.log` in the settings folder.

| What you see | Why |
|---|---|
| Nothing about `re_play` or `resident-evil` | The files are in another settings folder. A game with a `userdata` folder beside it reads only that one |
| "Allow native mods is off" | Turn it on in F1 > Manage mods, and restart |
| No "Play imported games" in F1, though the log says `re_play` loaded | All mods is off in F1 > Manage mods |
| "Resident Evil 2 not found" | The disc hasn't been scanned: F1 > Import |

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
cmake --build build/plugin && ctest --test-dir build/plugin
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
| `installer/` | what players run to install it, and what makes the zips |
| `tests/` | the add-on's tests, and the installer's |

## Releases

Set `VERSION`, say what's new for players in `installer/release-notes.md`, commit, then push a tag with the same
number (`git tag v0.3 && git push origin v0.3`). The `release`
workflow builds the add-on and the plugin for every system, tests them (the Windows plugin is only built), and
publishes a zip for each with its installer (`installer/package.py`), and their SHA-256 sums.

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
