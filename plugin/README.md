# RE-Play as a native plugin

RE-Play built outside the game, as `re_play.so`: it loads into Parasite Eve through the game's
native plugins (`mods/host/pe_plugin.h`). It reaches the game only through the plugin table and the
kit's services (`pe1.*` and `pe.*`, `mods/host/pe_kit_pe1.h` and `pe_kit_host.h`), plus
`imported_saves`, `enemy_control` and `enemy_battle`.

## Building

You need a checkout of the game that has the kit: K1 to K6b, or an integration branch of them.

```bash
cmake -S plugin -B build/plugin -DPE_SOURCE=/path/to/parasite-eve-pc -DCMAKE_BUILD_TYPE=Release
cmake --build build/plugin
```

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

These need the game to offer more (PE pull requests), unless noted:

- **Up to 7 foes.** `enemy_battle` takes 3 at once (`PE_ENEMY_BATTLE_FOES`); RE2's rosters take 7,
  and G's last form with its four arms takes 5.
- **Ending a foe from its controller.** An unhurt rider should go with its parent (G's arms), and
  the launcher's shot should end the Super Tyrant in RE2's blast. `enemy_control` has no action for
  either; the launcher sets the Tyrant's life to 0, so it dies the game's way.
- **A death clip of the controller's choice.** The Alligator's `canister` death, and the Tyrant's
  pose held as its parts fly.
- **Acting after Aya dies.** RE2's finishing moves (Mr. X, the Super Tyrant, the Alligator) and the
  crows landing and feeding: `think` stops when battle time does.
- **A zombie's room move.** One busy at something in the room (behaviour 10) can't bring that move
  into the battle: `enemy_battle.add` has no way to load it into the pack.
- **Area hits.** The close shotgun, grenade splash and Sparkshot need `PeHookEnemyDamage.spread`.
  The grenade and Sparkshot rows were provisional in RE-Play too, pending a measurement.
- **HD background packs** (`host-pe1/off/`), captions over the game, and the `ammo_types`,
  `weapon_look`, `field_audio` and game VRAM services.
- The plugin keeps its own copy of the import library's state. It registers RE2's enemy kinds into it
  itself (`src/pe_src_re2/pe_src_re2_enemies.c`, as the add-on does into the game's).
- Builds on Linux only so far, with no CI.
