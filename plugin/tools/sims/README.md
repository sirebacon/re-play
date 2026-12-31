# Design and balance sims

Three Python scripts that play RE2's fights on PE's battle model, reading the numbers from this repository's
own tables (RE2's enemy life in `src/pe_src_re2/pe_src_re2_enemies.c`, its battle rules in
`runtime/pe_re_battle_re2.c`, the presets in `runtime/pe_re_tuning_re2.c`). Nothing needs a disc.

| Script | What it reports |
| --- | --- |
| `re2_balance_sim.py` | Each room's fight by gun: shots, turns, how often Aya falls |
| `re2_preset_check.py` | The three presets on each scenario against their targets, and each with Assist's levels (`runtime/pe_re_assist.c`); exits 1 on a missed target |
| `re2_design_check.py` | The inventory and drops design on top of the presets: ammo cap, baton, BP, band, life cut |
| `re2_bp_check.py` | What BP is worth: playthroughs that earn it kill by kill and spend it by several plans, for three styles (fight, melee with the baton, avoid). `--held` prints the points the gun in hand holds per stage beside `BP_HELD` in `re2_design_check.py`; `--rooms` lists where Aya falls; `--shared` tries gun points that follow her to every gun |

Run from anywhere, for example `python3 plugin/tools/sims/re2_preset_check.py --trials 100 --seed 42`.
Rerun them when a disc row (plugin/docs/DISC_CHECKS.md) changes a guessed number: BP per kill, drop rates,
bag caps, the life cut or the custom gun boost.

The tests `re-sims` (the design model against the game pack's tables), `re-sims-balance` and `re-sims-design`
(short runs) are in `plugin/tests/CMakeLists.txt`.

## What the sims leave out

`re2_bp_check.py` lists these in its docstring too. Each needs a disc row before it can be modelled:

- BP per kill: the payouts in `runtime/pe_re_game_re2.c` are guesses (disc row "BP per kill").
- The BP Overhaul (`mods/pe_bp` in the kit, a preview build only) is counted with Heal and Energy Shot at its
  own prices; its other lines (Resistance, Fortitude, Barrier, Scan, Slow, Haste, Confuse, Preraise and the
  rest) are not, and its prices don't follow the presets.
- RE2's poison (spider spit, poison ivy) and whether the Overhaul's Resistance or Detox reach it.
- Item Capacity, gun Range and Bullets bought with BP, and the Active Time Aya's stats give.
