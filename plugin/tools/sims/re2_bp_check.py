#!/usr/bin/env python3
"""What BP is worth in RE-Play: whole playthroughs with BP earned kill by kill and spent by different players.

Kills pay the pack's points (runtime/pe_re_game_re2.c re2_kill_points), a gun point costs the preset's price
(pe_re_tuning_re2.c bp_gun_attack), and every gun keeps its own points. PE's BP Overhaul (mods/pe_bp) is
counted for the two lines this model plays: Heal and Energy Shot. Its other lines, and its poison resistance, aren't
in the model; its Fortitude answers effects no RE2 enemy has.

  python3 plugin/tools/sims/re2_bp_check.py [--trials 60] [--seed 42]
"""
import argparse
import functools
import re
import statistics
import sys
from concurrent.futures import ProcessPoolExecutor
from dataclasses import replace
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import re2_design_check as dc
import re2_preset_check as pc

# mods/pe_bp/bp_defs.c: what each rank costs, and what it gives in all
HEAL = ((150, {"heal_bonus": .15}), (250, {"heal_bonus": .15, "heal_cut": .15}), (350, {"heal_bonus": .30, "heal_cut": .15}))
SHOT = ((100, {"shot_bonus": .10}), (200, {"shot_bonus": .20}), (300, {"shot_bonus": .30}))

PLANS = {
    "none": "nothing spent",
    "starter": "all of stages 1-2 into the starting pistol, then left behind; nothing after",
    "starter+": "the same, then points into the gun in hand",
    "handgun": "everything into the handgun, whatever else is found",
    "hand": "points into the gun in hand",
    "mod": "the mod's Heal and Energy Shot only",
    "mod+hand": "the mod's two lines first, then the gun in hand",
}


@functools.lru_cache
def tables() -> tuple:
    text = (pc.TUNING_C.parent / "pe_re_game_re2.c").read_text(encoding="utf-8")
    body = re.search(r"int re2_kill_points\(int kind\) \{(.*?)\n\}", text, re.S)[1]
    pays = {int(k, 16): int(v) for k, v in re.findall(r"case (0x\w+): return (\d+);", body)}
    zombie = int(re.search(r"0x1F\) return (\d+);", body)[1])
    pays.update({k: zombie for k in range(0x10, 0x20)})
    tuning, prices = pc.TUNING_C.read_text(encoding="utf-8"), {}
    for block in re.split(r"(?=\.preset = )", tuning)[1:]:
        price = re.search(r"\.bp_gun_attack = (\d+)", block)
        prices[re.match(r'\.preset = "([^"]+)"', block)[1]] = int(price[1]) if price else 0
    return pays, prices


class Wallet:
    def __init__(self, plan: str, preset: str):
        self.plan, self.price, self.bp, self.earned, self.at = plan, tables()[1][preset], 0, 0, 1
        self.guns, self.ranks = {}, {"heal": 0, "shot": 0}

    def stage(self, st: int) -> None:
        if self.at < 3 <= st and self.plan.startswith("starter"):   # a better gun: its points stay behind with it
            self.guns, self.bp = {}, 0
        self.at = st

    def points(self, gun: str) -> int:
        return self.guns.get(gun, 0)

    def powers(self) -> dict:
        out = {}
        for key, line in (("heal", HEAL), ("shot", SHOT)):
            if self.ranks[key]:
                out.update(line[self.ranks[key] - 1][1])
        return out

    def earn(self, foes, gun: str) -> None:
        got = sum(tables()[0].get(em, 0) for em in foes) if self.price else 0   # no shop: kills pay nothing
        self.bp, self.earned = self.bp + got, self.earned + got
        if self.plan.startswith("mod"):
            for key, line in (("heal", HEAL), ("shot", SHOT)):
                while self.ranks[key] < len(line):
                    if self.bp < line[self.ranks[key]][0]:
                        return                                          # saves up for it
                    self.bp -= line[self.ranks[key]][0]
                    self.ranks[key] += 1
        early = self.plan.startswith("starter") and self.at < 3
        if self.plan in ("none", "mod") or (self.plan == "starter" and not early) or not self.price:
            return
        into = "handgun" if early or self.plan == "handgun" else gun
        if into != "none":
            self.guns[into] = self.guns.get(into, 0) + self.bp // self.price
            self.bp %= self.price


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--trials", type=int, default=60)
    ap.add_argument("--seed", type=int, default=42)
    args = ap.parse_args()
    presets = [dc.with_hp_cut(p) for p in pc.parse_presets(pc.TUNING_C.read_text(encoding="utf-8"))]
    jobs = {}
    with ProcessPoolExecutor(max_workers=6) as pool:
        for p in presets:
            for style in ("fight", "avoid"):
                for plan in PLANS if tables()[1][p.name] else ("none",):
                    d = replace(dc.DESIGNS[p.name], band=dc.BANDS[p.name], bp_plan=functools.partial(Wallet, plan))
                    for sc in dc.MAIN:
                        jobs[p.name, style, plan, sc] = pool.submit(dc.play, p, d, sc, style, args.trials, args.seed, .75)
        done = {k: f.result() for k, f in jobs.items()}
    for p in presets:
        for style in ("fight", "avoid"):
            rows = {plan: [done[p.name, style, plan, sc] for sc in dc.MAIN] for plan in PLANS if (p.name, style, plan, dc.MAIN[0]) in done}
            print(f"\n{p.name}, {style}: {statistics.mean(r['earned'] for r in rows['none']):.0f} BP earned a playthrough")
            for plan, rs in rows.items():
                late, first, boss = (statistics.mean(r[k] for r in rs) for k in ("late", "st1", "boss_lost"))
                print(f"  {plan:<10} deaths after stage 1 {late:5.2f}  stage 1 {first:4.2f}  to bosses {boss:4.2f}   {PLANS[plan]}")


if __name__ == "__main__":
    main()
