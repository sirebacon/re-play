# RE-Play as a native plugin

RE-Play built outside the game, as `re_play.so`: it loads into Parasite Eve through the game's
native plugins (`mods/host/pe_plugin.h`). It reaches the game only through the plugin table and the
kit's services (`pe1.*` and `pe.*`, `mods/host/pe_kit_pe1.h` and `pe_kit_host.h`), plus
`imported_saves`, `enemy_control` and `enemy_battle`.

## Building

You need the game's source: 0.18 and three changes that aren't in the game yet. Plain 0.18, or the game's `main`
without them, doesn't compile it (`pe_model_hd.h`, `PE_HOOK_WEAPON_SHOT` and `PE_HOOK_ACTOR_LIGHT` are missing).
`tools/pe_kit_checkout.sh` makes the checkout CI uses, from sirebacon/parasite-eve-pc `feat/actor-light-hook-0.18`. The
plugin built that way is meant to load into 0.18 itself too: see
[What works on Parasite Eve PC 0.18](#what-works-on-parasite-eve-pc-018).

```bash
plugin/tools/pe_kit_checkout.sh ../pe-kit
cmake -S plugin -B build/plugin -DPE_SOURCE=../pe-kit -DCMAKE_BUILD_TYPE=Release
cmake --build build/plugin
ctest --test-dir build/plugin
```

It builds as `re_play.so` on Linux (x86-64 and arm64), `re_play.dll` on Windows (CI cross-builds it with zig) and
`re_play.dylib` on macOS. A plugin loads only into a game for the same processor.

## Tests

The tests in `tests/` are RE-Play's own from the game's repository. They run without the game, and none needs a
disc. With one, three of them check far more. Set `PE_TEST_RE2_DISC` to your Resident Evil 2 disc image (the
`.bin` of track 1; disc 1 is Leon's, disc 2 Claire's):

```bash
PE_TEST_RE2_DISC="/path/to/disc1.bin" ctest --test-dir build/plugin -R "re-session|re-route|re-ui-draw" --output-on-failure
```

- `re-route` plays the story as a player would, from the first room to the ending, and says where it gets stuck.
  It takes up to 10 minutes, and is skipped without a disc. `PE_TEST_RE_SCENARIO_B=1` plays the B scenario.
- `re-session` walks every room and its scripts.
- `re-ui-draw` draws RE2's menus with the disc's own pictures.

They have no picture or sound of the game itself, and battles are only counted as won, not fought.

Some tests read the code instead of running it. Each has a self-test (`<name>-guard`) that feeds it made-up
good and bad files, so a check that stops finding things fails too. When one refuses a change, its message
names the file, the line and what to do instead:

- `re-game-names`: shared code (`runtime/`, `host-pe1/`, `enemy/`) names no game. A game's rules live in its
  own files (`*_re2.c`, `pe_re_battle_re2.c`) and reach shared code through the game pack. The few places that
  stay one game's by design are listed in `cmake/CheckGameNames.cmake` with the reason.
- `re-portability`: the importer, the runtime, the readers, the contracts and the stub host use no PE engine
  header, global or hook, and don't name PE or Aya. Another host adds its own list with `-DHOST_RULES`.
- `re-raw-reads`: bytes from a disc are read through `sdk/import/core/pe_bytes.h`, not by casting a pointer.
- `re-host-tail`: a `ReHost` member added after `bind_lifecycle` is read only once `RE_HOST_HAS` says the host
  has it, since an older host's table is shorter.
- `re-vram-writes`: every upload into the game's texture memory is claimed first (`compat/pe_vram_api.h`).
- `re-hazards`: mistakes that compile and pass on made-up data but break in play, each listed with its fix.
- `re-host-stub`: RE-Play runs on a second host (`host-stub/`) with none of the game, and on that host cut
  short at every member, so a host built before a member was added still works.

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
| `host-stub/` | A second host with none of the game, for the tests |
| `compat/` | Headers for services that only RE-Play's old branch of the game had, and that no PE PR offers |
| `shim/` | The entry, PE's host functions forwarded to the table and kits, SDL's jump table, and `kit_names.h` (made by `tools/gen_kit_names.py`) |
| `pe_import_sources.cmake` | The game's import library, compiled in from `PE_SOURCE` |

`host-pe1/pe_re_enemy_rules.c` is RE2's enemies on `enemy_control`. `host-pe1/pe_re_ammo_types.c` and
`host-pe1/pe_re_field_audio.c` are the `ammo_types` and `re_field_audio` services, which the game no
longer has. RE-Play's save provider is
`host-pe1/pe_re_card_saves.c`, on `imported_saves`.

## What works on Parasite Eve PC 0.18

Players need 0.18 or newer. It has the whole mod kit: khasinski/parasite-eve-pc#417 to #420 and #422 to #425 are in
the 0.18 tag, and so is everything in #415 (K3), which was closed because #426 brought its changes in.

**Needs a later game.** None of these four is in 0.18, nor offered to the game yet. RE-Play is written to run
without them, but that hasn't been tried in the running game:

| What | On 0.18 | Uses | Where the change is |
|---|---|---|---|
| HD pictures for models: people, enemies, doors, objects, weapons | The original pictures show; HD room pictures work | `texture_memory` (`hd`), `model_pictures` | sirebacon/parasite-eve-pc `feat/weapon-shot-0.18` |
| The Flamethrower without PE's own shot | PE's flash, gunfire and impact are seen and heard with the flames | `PE_HOOK_WEAPON_SHOT` | the same branch |
| Aya lit by each camera's three lights, as RE2 lights its player | She takes PE's two lights, with one colour from RE2's | `PE_HOOK_ACTOR_LIGHT` | sirebacon/parasite-eve-pc `feat/actor-light-hook-0.18` |
| RE2's own names on RE2's guns in Aya's equipment list and compare panel | PE's names show | `pe1.inventory` (`named_record`) | sirebacon/parasite-eve-pc `feat/weapon-item-names` |

The plugin builds only against a game with the first two and the fourth (see [Building](#building)); it builds
without the third.

**In 0.18.** What the plugin uses from those pull requests:

| What | Uses | PE PR |
|---|---|---|
| Up to 7 foes, a zombie's room move (behaviour 10) loaded into its pack | `enemy_battle` (`add_clip`) | #420 (K6b) |
| G's arms leave with G; the Alligator's `canister` death; the Super Tyrant held in the pose it was hit in while its parts fly | `enemy_control` (`leave`, `set_death`, `set_death_pose`, `defeat`) | #419 (K6) |
| RE2's finishing moves (Mr. X, the Super Tyrant, the Alligator) and the crows landing and feeding once Aya is down | `think_after_aya`, `PE_HOOK_PLAYER_DEFEAT` | #419 (K6), #415 (K3) |
| The shotguns, Custom Magnum, launcher, Sparkshot and rocket hitting RE2's foes, not only the aimed one | `PE_HOOK_ENEMY_DAMAGE` | #415 (K3) |
| PE's extra battle Junk and Requisition off while RE2 plays | `reward_rules` (RE-Play publishes it) | #422 |
| RE2's own weapon in Aya's hand, or none | `weapon_look` | #423 |
| A story pack's subtitles | `pe.draw` (`gpu_show_caption`) | #425 (K10) |

## Seen in the running game

Headless, with a save of the game and both discs, on Linux:

- Every RE2 room in the catalog (stages 1 to 7, Leon's scenario) loads, with no script instruction skipped.
- The street battle in 1-00 and a Game Over in 2-09.
- Room music plays and changes from room to room (listened to only as a recording's levels).
- Each gun's own ammo; a save made while RE2 plays holds PE's own counts and none of the plugin's stacks.
- Every kind of RE2 enemy, one at a time on PE's Fights page: each lands its blows. The crow, the Alligator,
  Mr. X and the Super Tyrant finish Aya. G's last form with its arms, in the train room (7-04).
- The grenade launcher with each of its rounds and the fire a flame round leaves, the Sparkshot, both shotguns,
  the Custom Magnum, the Rocket Launcher and the Flamethrower, fired into six zombies (a test build handed Aya the guns and
  gathered the zombies).

Install `resident-evil.pemod` as well, and scan the discs with it there: the plugin's readers and the
library's have to be the same version.

## Not in this build yet

What is to be built, in order, is in [docs/PLAN.md](docs/PLAN.md). What needs a disc or the game to check is
in [docs/DISC_CHECKS.md](docs/DISC_CHECKS.md).

- Not seen in the game: the other bosses in their own rooms, the Alligator's canister, the
  Super Tyrant's rocket launcher, dialogue and door sounds, Claire's scenario.
- G's last form's entrance, swallow, death and eyes haven't been seen in the game (no import is needed for them).
  Not carried from RE2: Aya's own
  death in its mouth, and the page and palette RE2 gives its eyes.
- The guns that hit by RE2's own boxes and damage (`host-pe1/pe_re_area_re2.c`) do so as for a level shot (the
  Flamethrower also tips up or down): walls in the way aren't looked at, nor, but for its flames, foes' heights.
- Aya takes each camera's three lights and its ambient colour on every part of her, as RE2 lights its player, on a
  game with `PE_HOOK_ACTOR_LIGHT`; not seen in the game yet. On a game without it she is lit by the game's own two
  lights, with one colour from RE2's. Everybody and everything else in the room takes RE2's lights as RE2 does,
  side by side.
- Everybody has RE2's own shadow, each kind its size. How dark RE2 draws them hasn't been compared in the game,
  nor has Aya's, which takes the size RE2 gives Claire and Ada.
- **HD packs** (`docs/HD_PACKS.md`): room pictures and, on a game later than 0.18, models. Items and pictures drawn
  over the game aren't in HD yet, nor is a room picture while it scrolls or its lines move.
- The plugin keeps its own copy of the import library's state. It registers RE2's readers and enemy kinds
  into it itself (`src/pe_src_re2/`, as the add-on does into the game's).
- Run on Linux x86-64 only so far. The Linux arm64, Windows and macOS builds haven't been tried in the game.
