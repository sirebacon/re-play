# Design and balance sims

Five Python scripts that play RE2's fights on PE's battle model, reading the numbers from this repository's
own tables (RE2's enemy life in `src/pe_src_re2/pe_src_re2_enemies.c`, its battle rules in
`runtime/pe_re_battle_re2.c`, the presets in `runtime/pe_re_tuning_re2.c`). Nothing needs a disc.

| Script | What it reports |
| --- | --- |
| `re2_balance_sim.py` | Each room's fight by gun: shots, turns, how often Aya falls |
| `re2_preset_check.py` | The three presets on each scenario against their targets, and each with Assist's levels (`runtime/pe_re_assist.c`); exits 1 on a missed target |
| `re2_design_check.py` | The inventory and drops design on top of the presets: ammo cap, baton, BP, band, life cut |
| `re2_partner_check.py` | Ada's and Sherry's fights by themselves: each of their rooms, fought or run from |
| `re2_bp_check.py` | What BP is worth: playthroughs that earn it kill by kill and spend it by several plans, for three styles (fight, melee with the baton, avoid). `--held` prints the points the gun in hand holds per stage beside `BP_HELD` in `re2_design_check.py`; `--rooms` lists where Aya falls; `--shared` tries gun points that follow her to every gun; `--overhaul-scale` tries other Overhaul prices; each result has its 90% range, herbs used, life lost and minutes fighting, and the plans heal, shot and mix check that no one buy wins out |

Run from anywhere, for example `python3 plugin/tools/sims/re2_preset_check.py --trials 100 --seed 42`.
Rerun them when a disc row (plugin/docs/DISC_CHECKS.md) changes a guessed number: BP per kill, drop rates,
bag caps, the life cut or the custom gun boost.

The tests `re-sims` (the design model against the game pack's tables), `re-sims-balance`, `re-sims-partner` and `re-sims-design`
(short runs) are in `plugin/tests/CMakeLists.txt`.

## Life and herbs

`re2_design_check.py` (and so `re2_bp_check.py`) carries Aya's life from room to room. She mixes the herbs and
sprays she finds as a player would (G+R and G+G+G full, G+G half, a Green a quarter; a Blue only cures poison, which
isn't modelled, so G+B, G+G+B and G+R+B heal as the mix without it; mixes a room already holds count as they are), heals between rooms when she is under 60%, and uses one in a fight when PE's
Heal can't save her. A lost fight is played again from the save, and she leaves it as she came in. The counts in
`re2_balance_sim.py` `*_RECOVERY_BY_STAGE` come from `tools/audit/re_play_rdt_audit.py --recovery` on the original
discs (2026-12-31); HUNK's spray count is still a guess. `--no-recovery` in
`re2_bp_check.py`, or `Design(recovery=False)`, gives the old model, where every fight starts at full life.

A death target like RPG Balanced's 0.10 needs 100 runs or more: at 40 the range is about ±0.05.

## Aya, Ada and Sherry

Every death, herb and round the other scripts report is Aya's. The rooms where RE2 has you play Ada (Leon's game) or
Sherry (Claire's) are theirs: they have their own life and things, no Parasite Energy and none of Aya's BP points, and
what they pick up never reaches her. `re2_partner_check.py` holds who plays where, what they carry and their fights;
`re2_design_check.py` and `re2_bp_check.py` play those between Aya's and give Ada and Sherry a line of their own
(`re2_design_check.py --no-partners` leaves them out). Ada shoots with her own handgun; Sherry has no weapon and runs.
The simulator's stage 3 has one of Aya's fights fewer for it: the corridor 3-05.

## What the sims leave out

`re2_bp_check.py` lists these in its docstring too. Each needs a disc row before it can be modelled:

- The cockroach tunnels Ada and Sherry go through (run past).
- The bag's slots: herbs are carried without a limit. PE starts full in every fight.
- BP per kill: the payouts in `runtime/pe_re_game_re2.c` are guesses (disc row "BP per kill").
- The BP Overhaul (`mods/pe_bp` in the kit, a preview build only) is counted with Heal and Energy Shot at each
  preset's price (`upgrade_price` in the tuning, times the Overhaul's own, read from the kit when `PE_SOURCE` names
  one); its other lines (Resistance, Fortitude, Barrier, Scan, Slow, Haste, Confuse, Preraise and the rest) are not.
- Item Capacity steps aren't bought by any plan; `re2_bp_check.py` prints what the whole bag costs per preset.
- RE2's poison (spider spit, poison ivy) and whether the Overhaul's Resistance or Detox reach it.
- Item Capacity, gun Range and Bullets bought with BP, and the Active Time Aya's stats give.
