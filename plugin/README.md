# RE-Play as a native plugin

RE-Play built outside the game, as `re_play.so`: it loads into Parasite Eve through the game's
native plugins (`mods/host/pe_plugin.h`). It reaches the game only through the plugin table and the
kit's services (`pe1.*` and `pe.*`, `mods/host/pe_kit_pe1.h` and `pe_kit_host.h`), plus
`imported_saves`, `enemy_control` and `enemy_battle`.

## Building

You need a checkout of the game that has the kit: K1 to K6b, or an integration branch of them.
`tools/pe_kit_checkout.sh` makes the one CI uses.

```bash
plugin/tools/pe_kit_checkout.sh ../pe-kit
cmake -S plugin -B build/plugin -DPE_SOURCE=../pe-kit -DCMAKE_BUILD_TYPE=Release
cmake --build build/plugin
ctest --test-dir build/plugin -LE known-failing
```

It builds as `re_play.so` on Linux, `re_play.dll` on Windows (CI cross-builds it with zig) and `re_play.dylib`
on macOS. The tests in `tests/` are RE-Play's own from the game's repository, built on the runtime alone;
`tests/CMakeLists.txt` says which are still to come over, and which two were already failing at the handoff.

On Linux the build links with `--no-undefined`, so every name the plugin still takes from the game
by link shows up as an error, and only `pe_plugin_entry` is exported.

To run it, put `re_play.so` in the `mods` folder beside `pe_mods.ini` and turn on F1 > Manage mods >
Allow native mods. The setting takes effect at the next start.

## Layout

| Folder | What |
|---|---|
| `runtime/` | RE-Play's runtime, as it was at the handoff (6e3a0896a) |
| `host-pe1/` | Its PE adapter. These files are force-included with `shim/re_kit_pre.h`, so the game's names read from the kit |
| `import/` | Import code RE-Play needs that the game lacks (its world types, the audit) |
| `enemy/` | The blow and jump rules: game-neutral data and steps |
| `compat/` | Headers for services that only RE-Play's old branch of the game had |
| `shim/` | The entry, PE's host functions forwarded to the table and kits, SDL's jump table, and `kit_names.h` (made by `tools/gen_kit_names.py`) |
| `pe_import_sources.cmake` | The game's import library, compiled in from `PE_SOURCE` |

`host-pe1/pe_re_enemy_rules.c` is RE2's enemies on `enemy_control`. RE-Play's save provider is
`host-pe1/pe_re_card_saves.c`, on `imported_saves`.

## Not in this build yet

- HD background packs (`host-pe1/off/`), captions over the game, and the `ammo_types`,
  `weapon_look` and `field_audio` services: the game's release has none of them.
- The plugin keeps its own copy of the import library's state.
- The room-battle director: when an RE2 room's battle starts and who joins it, on `enemy_battle`.
- From the enemy rules: poison, blood effects, Aya's own RE2 hold clips, riders and summons, the
  canister and the launcher, and keeping foes out of each other's way.
