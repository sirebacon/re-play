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
| `compat/` | Headers for services that only RE-Play's old branch of the game had, and that no PE PR offers |
| `shim/` | The entry, PE's host functions forwarded to the table and kits, SDL's jump table, and `kit_names.h` (made by `tools/gen_kit_names.py`) |
| `pe_import_sources.cmake` | The game's import library, compiled in from `PE_SOURCE` |

`host-pe1/pe_re_enemy_rules.c` is RE2's enemies on `enemy_control`. RE-Play's save provider is
`host-pe1/pe_re_card_saves.c`, on `imported_saves`.

## Needs PE pull requests not yet merged

The plugin uses these, so it builds only against a game that has them (the kit integration branch
merges them all):

| What | Uses | PE PR |
|---|---|---|
| Up to 7 foes, a zombie's room move (behaviour 10) loaded into its pack | `enemy_battle` (`add_clip`) | #420 (K6b) |
| G's arms leave with G; the Alligator's `canister` death; the Super Tyrant held in the pose it was hit in while its parts fly | `enemy_control` (`leave`, `set_death`, `set_death_pose`, `defeat`) | #419 (K6) |
| RE2's finishing moves (Mr. X, the Super Tyrant, the Alligator) and the crows landing and feeding once Aya is down | `think_after_aya`, `PE_HOOK_PLAYER_DEFEAT` | #419 (K6), #415 (K3) |
| The close shotgun, grenade splash and Sparkshot hitting more than the aimed foe | `PeHookEnemyDamage.spread` | #415 (K3) |
| PE's extra battle Junk and Requisition off while RE2 plays | `reward_rules` (RE-Play publishes it) | #422 |
| RE2's own weapon in Aya's hand, or none | `weapon_look` | #423 |

## Not in this build yet

- The grenade splash and Sparkshot numbers (radius, share, cone) were provisional in RE-Play too:
  RE2's own weapon code isn't in the sources here to take them from.
- None of the above has been seen in a running game yet.
- **HD background packs** (`host-pe1/off/`), captions over the game, and the `ammo_types` and
  `field_audio` services, which move into the plugin (no PE change needed). The game VRAM service was
  diagnostics only and isn't coming back.
- The plugin keeps its own copy of the import library's state. It registers RE2's enemy kinds into it
  itself (`src/pe_src_re2/pe_src_re2_enemies.c`, as the add-on does into the game's).
- Builds on Linux only so far, with no CI.
