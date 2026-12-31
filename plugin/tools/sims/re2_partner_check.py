#!/usr/bin/env python3
"""Ada's and Sherry's fights, apart from Aya's: what they carry, where they are played and how they fare.

    python3 plugin/tools/sims/re2_partner_check.py [--trials 400] [--seed 42]

RE2 has the player be Ada (Leon's game) or Sherry (Claire's) for a few rooms. They are not Aya: RE-Play puts her
things aside and gives them back after (runtime/pe_re_aside.h), so nothing here comes out of Aya's life, herbs or
rounds, and nothing they pick up reaches her. What differs in a fight (runtime/pe_re_game_re2.c k_sub_players,
host-pe1/pe_re_stand_in_pe1.c):

  life     a full bar as she takes over, at Aya's level: PE's fights read the one record both use
  PE       none: no Heal, no Energy Shot, no Liberate
  Ada      her own handgun, 13 rounds in it and 45 more, and a First Aid Spray; none of Aya's BP points or parts
  Sherry   a First Aid Spray and no weapon. PE has no fight without one, so for now Aya's stays in her hand; she is
           played here as somebody who runs, which works at the first try
  either   runs when she is nearly out of life or has nothing left to shoot

Where they are played, traced from the room scripts of the original discs (2026-12-31; the Saves to Change_player and
the tests of who is played that re_play_rdt_audit.py --players lists):

  Ada      3-0B, 3-05, 3-06, back in 3-05; then from 4-03 into 4-04, 4-05, 4-0B, 4-09 and 4-10
  Sherry   3-07, 3-05, 3-06, back in 3-05; in scenario A also from 3-0A through 4-00, 4-01 and 4-0F, back in 4-0C

Left out: the cockroaches of 4-0B and 4-0F, which are run past; RE2's holds, which one press gets them out of.
A kill in their rooms still pays Aya's EXP and BP, as far as the code tells; nobody has checked that in the game.
"""
from __future__ import annotations

import argparse
from dataclasses import dataclass, replace
import random

import re2_balance_sim as sim
import re2_preset_check as pc


@dataclass(frozen=True)
class Partner:
    name: str
    rounds: int                 # for her own handgun; 0: she has no weapon and runs
    kit: tuple                  # recovery items she comes with, each the share of Max_life it gives


ADA = Partner("Ada", 13 + 45, (1.0,))
SHERRY = Partner("Sherry", 0, (1.0,))
RUNS_BELOW = 0.30               # her life when she gives up a fight, with nothing left to heal with

ROOMS = {e.room: e for e in (
    sim.RoomEncounter("3-05 A", "Basement corridor (2 dogs)", 3, (0x20, 0x20), (), 99.0),
    sim.RoomEncounter("3-05 B", "Basement corridor (4 zombies)", 3, (0x1F, 0x1F), (0x1F, 0x1F), 3.5),
    sim.RoomEncounter("3-05 B, Claire's", "Basement corridor (3 zombies)", 3, (0x1F, 0x1F), (0x1F,), 3.5),
    sim.RoomEncounter("4-05", "Sewer passage (2 giant spiders)", 4, (0x25, 0x25), (), 99.0),
)}


@dataclass(frozen=True)
class Part:
    """One stretch as somebody else: she starts it with her own things, whole again."""
    who: Partner
    stage: int
    rooms: tuple
    reach: tuple = ()           # recovery items lying in rooms she walks through, that Aya comes to later


PARTS: dict[str, tuple[Part, ...]] = {
    "leon_a": (Part(ADA, 3, ("3-05 A",)), Part(ADA, 4, ("4-05",), (("spray", 2),))),
    "leon_b": (Part(ADA, 3, ("3-05 B",)), Part(ADA, 4, ("4-05",), (("spray", 2),))),
    "claire_a": (Part(SHERRY, 3, ("3-05 A",)), Part(SHERRY, 4, (), (("spray", 1), ("blue", 2)))),
    "claire_b": (Part(SHERRY, 3, ("3-05 B, Claire's",)),),
    "hunk": (),
}


def parts_of(scenario: str, stage: int) -> list[Part]:
    return [p for p in PARTS[scenario] if p.stage == stage]


def play_part(part: Part, preset: pc.Preset, level: int, hp_mult: float, enemies: dict, rules: sim.Re2Rules,
              rng: random.Random, run_past: bool = False) -> dict:
    """She plays her rooms at Aya's level. A lost fight is a Game Over, played again from the save and won.
    run_past: Ada runs from everything too, as the "avoid" style does. `beaten` lists the foes that pay."""
    at, who = part.stage - 1, part.who
    gun = pc.with_headshots(next(w for w in sim.WEAPONS if w.ammo_type == "handgun"), preset)
    band = replace(pc.band_at(level, part.stage), gun_plus=0, aya_max_pe=0)
    life, kit, rounds = 1.0, list(who.kit), who.rounds
    out = {"who": who.name, "fights": 0, "deaths": 0, "ran": 0, "items": 0, "taken": 0.0, "secs": 0.0, "rounds": 0,
           "beaten": [], "rooms": []}
    for room in part.rooms:
        enc, before = ROOMS[room], (life, list(kit))
        r = sim.simulate_encounter(
            enc, enemies, gun, band, rules, 1, rng.randint(1, 10**9), headshot_scale=1.0,
            hp_scale=preset.hp[at] * hp_mult, boss_hp_scale=preset.boss_hp[at] * hp_mult,
            attack_gap_override=preset.gap or None, bystander_delay_mult=preset.hearing[at] ** -1.25,
            use_pe_heal=False, use_pe_offense=False, boss_cap=preset.boss_cap, start_hp=life, kit=kit,
            run_below=RUNS_BELOW, max_turns=0 if run_past or not who.rounds else rounds // gun.shots)
        lost, ran = r["death_pct"] > 0, r["ran_pct"] > 0
        out["fights"] += 1
        out["deaths"] += lost
        out["ran"] += ran
        out["items"] += r["items_used"]
        out["taken"] += r["hp_taken"]
        out["secs"] += r["avg_s"]
        out["rooms"].append((room, lost))
        used = min(rounds, round(r["avg_turns"]) * gun.shots)
        rounds, out["rounds"] = rounds - used, out["rounds"] + used
        life, kit[:] = before if lost else (r["end_hp"], kit)
        if not ran:
            out["beaten"] += enc.initial_foes + enc.bystanders
    return out


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--trials", type=int, default=400)
    ap.add_argument("--seed", type=int, default=42)
    args = ap.parse_args()
    import re2_design_check as dc                               # it plays these parts between Aya's fights
    enemies, rules = sim.build_enemy_table(sim.parse_re2_life()), sim.parse_re2_rules()
    presets = [dc.with_hp_cut(p) for p in pc.parse_presets(pc.TUNING_C.read_text(encoding="utf-8"))]
    print("Ada and Sherry by themselves, at the level Aya is expected to have (Classic: RPG Balanced's)")
    for p in presets:
        print(f"\n=== {p.name} ===")
        print(f"{'Who':<7} {'Room':<17} {'Fight':<33} {'Plays':<6} {'Die%':>5} {'Ran%':>5} {'Hurt%':>6} {'Spray':>5} "
              f"{'Rounds':>6} {'Time':>6}")
        seen = set()
        for scenario, parts in PARTS.items():
            for part in parts:
                for room in part.rooms:
                    for run_past in ((False, True) if part.who.rounds else (True,)):
                        if (part.who.name, room, run_past) in seen:
                            continue
                        seen.add((part.who.name, room, run_past))
                        level = round(dc.expected_level("RPG Balanced", part.stage, 0.5))
                        rng, one = random.Random(args.seed), replace(part, rooms=(room,))
                        rs = [play_part(one, p, level, 1.0, enemies, rules, rng, run_past) for _ in range(args.trials)]
                        mean = {k: sum(r[k] for r in rs) / len(rs) for k in ("deaths", "ran", "taken", "items", "rounds",
                                                                              "secs")}
                        print(f"{part.who.name:<7} {room:<17} {ROOMS[room].label:<33} {'runs' if run_past else 'fights':<6} "
                              f"{mean['deaths'] * 100:5.1f} {mean['ran'] * 100:5.1f} {mean['taken']:6.1f} "
                              f"{mean['items']:5.2f} {mean['rounds']:6.1f} {mean['secs']:5.1f}s")


if __name__ == "__main__":
    main()
