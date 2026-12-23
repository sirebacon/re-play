# Example add-on for Parasite Eve PC: Resident Evil and Dino Crisis

This is an example of an import add-on for [Parasite Eve PC](https://github.com/khasinski/parasite-eve-pc). It
reads models, animations, sounds, rooms and more from your own Resident Evil 1, 2, 3 and Dino Crisis discs. It
contains no game data.

It is meant to be copied: [make it your own](#make-it-your-own) and develop it in your repository. This one is only
the starting point.

**State:** all readers work on made-up files. Nobody has tried them on real discs through the add-on yet. The game
loads add-ons from [this pull request](https://github.com/khasinski/parasite-eve-pc/pull/410) on.

## Try it

1. Build the game from the `feat/import-addons` branch (or from `main` once the pull request is merged).
2. Build the add-on (below), or take `resident-evil.pemod` from the Releases page.
3. Put `resident-evil.pemod` in the `mods` folder beside the game's settings and start the game.
4. `pe_mods.log`, in the same place as the settings, should say
   `pe_addons: resident-evil.pemod: Resident Evil and Dino Crisis 0.2, 73 readers`.
5. Put your disc image in the import folder and open F1 > Import, as before.

## Build

You need [zig](https://ziglang.org). The tests also need CMake and Python 3. On Windows, use a shell such as Git Bash
or MSYS2.

```sh
./build.sh                       # makes build/resident-evil.pemod
cmake -S . -B build/test && cmake --build build/test && ctest --test-dir build/test --output-on-failure
```

The readers' own tests on made-up files are in `tests/game/`. They need the game's source beside this folder:

```sh
cmake -S ../parasite-eve-pc -B build-game -DPE_MODS=ON -DBUILD_TESTING=ON -DPE_TEST_ADDON_SOURCE=$PWD
cmake --build build-game && ctest --test-dir build-game -R '^mod-addon-'
```

## What is where

| Folder | What is in it |
|---|---|
| `src/` | the readers, one folder per game: the code you will work on |
| `src/play/` | data for playing imported rooms; nothing uses it yet |
| `guest/addon.c` | what the game calls, and the list of everything the add-on registers |
| `sdk/` | code shared with the game's importer, copied from it. `sdk/import/world` has the Resident Evil room code |
| `tests/` | the tests |

The add-on is one WebAssembly file. The game runs it in a sandbox: it gets the bytes of a file from the disc and hands
back what it decoded. It can't open files or use the network. The format is described in `docs/IMPORT_ADDONS.md` in
the game's repository.

## Make it your own

1. **Copy it.** Press **Use this template** > **Create a new repository**. You get a repository of your own with
   these files. (Fork instead if you want to keep the history and the link to this one.)
2. **Choose a licence.** This repository has none, because most of the code is sirebacon's and the choice is theirs.
   Keep `NOTICES.md`: it has the MIT notices of biohazard-utils and BioRand and the credit to MeganGrass, whose
   bio2-ds data is used with permission. The notices are also built into the add-on.
3. **Name it.** The version is in `VERSION`. The name players see is in `addon_manifest` in `guest/addon.c`. To
   rename the file, change `resident-evil.pemod` in `build.sh`, `CMakeLists.txt`, `tests/` and `.github/workflows/`.
4. **Add a reader.** Put it in `src/<game>/` and register it in that game's `init`, just as in the game
   (`pe_imp_add_reader`). `build.sh` picks up new files by itself. Raise the reader's `version` when its output
   changes.
5. **Bring over other work.** Paths map like this:

   | In parasite-eve-pc | Here |
   |---|---|
   | `mods/pe_src_re1`, `re2`, `re3`, `dc1` | `src/pe_src_re1`, ... |
   | `mods/import/world`, `mods/import/core` | `sdk/import/world`, `sdk/import/core` |
   | `tests/pe_mod_<name>_test.c` | `tests/game/<name>.c` |

6. **Release it.** Set `VERSION`, commit, then push a tag with the same number:

   ```sh
   git tag v0.3 && git push origin v0.3
   ```

   The `release` workflow builds and tests the add-on and publishes the `.pemod` file with its SHA-256.

## Credits

See [NOTICES.md](NOTICES.md).

- **sirebacon**: most of the readers, and RE-Play itself (`plugin/`).
- **Chris Hasinski (khasinski)**: Parasite Eve PC, its mod host and kit, and this add-on template.
- **FeverDreams420**: the imported-enemy engine RE-Play's enemy rules grew from.
- **MeganGrass**: bio2-ds, the Resident Evil 2 decompilation that parts of the RE2 data and numbers come from.
- **Ted John**: biohazard-utils and BioRand (MIT), whose tables and layouts are adapted here.
- **Patrice Mandin**: the reevengi notes, consulted.
