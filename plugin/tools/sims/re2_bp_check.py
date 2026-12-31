#!/usr/bin/env python3
"""What BP is worth in RE-Play: whole playthroughs with BP earned kill by kill and spent by different players.

Kills pay the pack's points (runtime/pe_re_game_re2.c re2_kill_points), a gun point costs the preset's price
(pe_re_tuning_re2.c bp_gun_attack), a baton point its own (bp_melee_attack), and every gun keeps its own points
(PE's Bonus Point screen raises one weapon). PE's BP Overhaul (mods/pe_bp, a preview build only) is counted for the
two lines this model plays, Heal and Energy Shot, at each preset's price (pe_re_tuning_re2.c upgrade_price, times the
Overhaul's own; RE-Play hands it to the kit's bp service). The whole bag's cost at the preset's Item Capacity prices
(bp_capacity, rising bp_capacity_rise a step) is printed first; this model doesn't buy bag steps.

Three play styles, as re2_design_check.py: "fight" clears every room with guns, "melee" takes small zombie groups
with the baton, "avoid" fights only bosses and rooms that block the way.

  python3 plugin/tools/sims/re2_bp_check.py [--trials 60] [--seed 42] [--shared] [--rooms] [--held]
                                           [--overhaul-scale RPG=1.5,Hard=2.25] [--no-recovery]

  --shared          gun Attack points count on every gun (a design choice to try; the game keeps them per gun)
  --rooms           the rooms each plan loses most
  --held            the points a player who spends on the gun in hand holds at each stage's end, set beside
                    re2_design_check.py BP_HELD (which sets the enemy life cut): rerun after the disc row "BP per kill"
  --overhaul-scale  try other Overhaul prices per preset, in place of upgrade_price
  --no-recovery     the old model: every fight at full life and no herbs

Aya's life carries from room to room and she spends the herbs and sprays she finds (re2_design_check.py
add_recovery and field_heal; their counts come from the disc scan in re2_balance_sim.py). Each plan prints
deaths after stage 1 with its 90% range, then herbs used, life lost (in full bars) and minutes fighting a playthrough,
which is where baton points show: they shorten melee fights and spare herbs rather than save lives. The plans
"heal", "shot" and "mix" check that no one buy wins out: a mixed spend should do about as well as any single line.

Deaths, herbs and life are Aya's alone. Ada and Sherry fight their own rooms (re2_partner_check.py) and get a line of
their own under each style.

Not in the model yet: the bag's slots (herbs are carried without a limit), PE that runs low between rooms (every fight
starts with a full PE bar), RE2's poison (spiders, poison ivy) and so the Overhaul's Poison Resistance and Detox, the
Overhaul's other lines and the PE powers they lower (Medic, Barrier, Haste, Gene Heal, Preraise, Full Recover),
Fortitude (no RE2 enemy halves her life or sets it to 1), and the shop's Item Capacity and gun Range/Bullets steps,
which only spend BP here as far as a plan says so.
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

# mods/pe_bp/bp_defs.c: what each rank gives in all (its line_defs texts), and what it costs. The prices are read from
# the kit when PE_SOURCE names a checkout (the plugin's build does), else the copy here; --overhaul-scale tries others.
HEAL_GIVES = ({"heal_bonus": .15}, {"heal_bonus": .15, "heal_cut": .15}, {"heal_bonus": .30, "heal_cut": .15})
SHOT_GIVES = ({"shot_bonus": .10}, {"shot_bonus": .20}, {"shot_bonus": .30})
COPIED_PRICES = {"heal": (150, 250, 350), "energy_shot": (100, 200, 300)}


def kit_defs() -> Path | None:
    import os
    for root in (os.environ.get("PE_SOURCE"), str(Path(__file__).resolve().parents[3] / "pe-kit")):
        if root and (Path(root) / "mods/pe_bp/bp_defs.c").is_file():
            return Path(root) / "mods/pe_bp/bp_defs.c"
    return None


@functools.lru_cache
def overhaul_prices() -> tuple[dict, str]:
    """Each line's rank prices, and where they came from."""
    path = kit_defs()
    if not path:
        return COPIED_PRICES, "copied from mods/pe_bp/bp_defs.c (set PE_SOURCE to read the kit's)"
    text = path.read_text(encoding="utf-8")
    tiers = {t: (int(a), int(b)) for t, a, b in re.findall(r"case '(\w)': return (\d+)u \+ (\d+)u \* \(unsigned\)rank", text)}
    tiers.update({t: (0, int(b)) for t, b in re.findall(r"case '(\w)': return (\d+)u \* \(unsigned\)rank", text)})
    out = {}
    for key in COPIED_PRICES:
        tier = re.search(r'\{"%s", "[^"]*", \'(\w)\'' % key, text)
        if not tier or tier[1] not in tiers:
            return COPIED_PRICES, f"copied: {path} no longer reads as expected"
        a, b = tiers[tier[1]]
        out[key] = tuple(a + b * r for r in (1, 2, 3))
    return out, f"read from {path}"


OVERHAUL_SCALE: dict = {}          # preset name -> price multiplier (--overhaul-scale), a design to try


def scale_of(preset: str, key: str) -> float:
    """The preset's price for an Overhaul line, times the Overhaul's: --overhaul-scale, else RE-Play's own
    (PeReCombatTuning.upgrade_price, which pe_re_shop_pe1.c hands the kit's bp service)."""
    if preset in OVERHAUL_SCALE:
        return OVERHAUL_SCALE[preset]
    return tables()[3].get(preset, {}).get(key, 100) / 100


def lines(preset: str) -> tuple:
    """(key, ((price, gives), ...)) for the Overhaul's two lines this model plays, at the preset's prices."""
    prices = overhaul_prices()[0]
    return tuple((key, tuple((round(c * scale_of(preset, src)), g) for c, g in zip(prices[src], gives)))
                 for key, src, gives in (("heal", "heal", HEAL_GIVES), ("shot", "energy_shot", SHOT_GIVES)))


BAG_START = 10                     # PE's New Game bag (Inv_InitNewGameInventory), one place a bought step


def bag_cost(preset: str) -> tuple:
    """(steps, BP) to grow the bag from its New Game size to the preset's cap at its Item Capacity prices."""
    first, rise, cap = tables()[4].get(preset, (0, 0, 0))
    steps = max(cap - BAG_START, 0) if first else 0
    return steps, sum(first + rise * n for n in range(steps))

PLANS = {
    "none": "nothing spent",
    "baton": "everything into the baton (melee style only)",
    "starter": "all of stages 1-2 into the starting pistol, then left behind; nothing after",
    "starter+": "the same, then points into the gun in hand",
    "handgun": "everything into the handgun, whatever else is found",
    "hand": "points into the gun in hand",
    "mod": "the mod's Heal and Energy Shot only",
    "mod+hand": "the mod's two lines first, then the gun in hand",
    "heal": "the mod's Heal only",
    "shot": "the mod's Energy Shot only",
    "mix": "a bit of everything: Heal, the gun in hand, Energy Shot (and the baton when meleeing) in turn",
}


@functools.lru_cache
def tables() -> tuple:
    text = (pc.TUNING_C.parent / "pe_re_game_re2.c").read_text(encoding="utf-8")
    body = re.search(r"int re2_kill_points\(int kind\) \{(.*?)\n\}", text, re.S)[1]
    pays = {int(k, 16): int(v) for k, v in re.findall(r"case (0x\w+): return (\d+);", body)}
    zombie = int(re.search(r"0x1F\) return (\d+);", body)[1])
    pays.update({k: zombie for k in range(0x10, 0x20)})
    tuning, prices, melee, upgrades, bag = pc.TUNING_C.read_text(encoding="utf-8"), {}, {}, {}, {}
    for block in re.split(r"(?=\.preset = )", tuning)[1:]:
        name = re.match(r'\.preset = "([^"]+)"', block)[1]
        price = re.search(r"\.bp_gun_attack = (\d+)", block)
        baton = re.search(r"\.bp_melee_attack = (\d+)", block)
        prices[name] = int(price[1]) if price else 0
        melee[name] = int(baton[1]) if baton else 0
        upgrades[name] = {k: int(v) for k, v in re.findall(r'\{"(\w+)", (\d+)\}', block.split(".upgrade_price", 1)[-1][:200])
                          } if ".upgrade_price" in block else {}
        num = lambda f: int(m[1]) if (m := re.search(r"\.%s = (\d+)" % f, block)) else 0
        bag[name] = (num("bp_capacity"), num("bp_capacity_rise"), num("bag_cap"))
    return pays, prices, melee, upgrades, bag


class Wallet:
    def __init__(self, plan: str, preset: str, shared: bool = False, sink: list | None = None):
        self.plan, self.price, self.bp, self.earned, self.at = plan, tables()[1][preset], 0, 0, 1
        self.melee, self.shared = tables()[2][preset], shared
        self.guns, self.ranks, self.history = {}, {"heal": 0, "shot": 0}, {}
        self.lines, self.turn = dict(lines(preset)), 0
        if sink is not None:
            sink.append(self)

    def stage(self, st: int) -> None:
        if st != self.at:
            self.history[self.at] = dict(self.guns)
        if self.at < 3 <= st and self.plan.startswith("starter"):   # a better gun: its points stay behind with it
            self.guns, self.bp = {}, 0
        self.at = st

    def held(self) -> dict:
        """Points on each weapon at each stage's end (the last stage as the run ended)."""
        return {**self.history, self.at: dict(self.guns)}

    def points(self, gun: str) -> int:
        if self.shared and gun != "none":
            return sum(n for g, n in self.guns.items() if g != "none")
        return self.guns.get(gun, 0)

    def powers(self) -> dict:
        out = {}
        for key, line in self.lines.items():
            if self.ranks[key]:
                out.update(line[self.ranks[key] - 1][1])
        return out

    def offers(self, gun: str) -> dict:
        """What the next point or rank of each kind costs now."""
        out = {k: line[self.ranks[k]][0] for k, line in self.lines.items() if self.ranks[k] < len(line)}
        if gun != "none" and self.price:
            out["gun"] = self.price
        if gun == "none" and self.melee:
            out["baton"] = self.melee
        return out

    def buy_mixed(self, gun: str) -> None:
        """heal / shot / mix: buy in turn, saving up for the next one."""
        while True:
            off = self.offers(gun)
            order = ["heal"] if self.plan == "heal" else ["shot"] if self.plan == "shot" else \
                [k for k in ("heal", "gun", "shot", "baton") if k in off]
            order = [k for k in order if k in off]
            if not order:
                return
            what = order[self.turn % len(order)]
            if self.bp < off[what]:
                return
            self.bp -= off[what]
            self.turn += 1
            if what in self.ranks:
                self.ranks[what] += 1
            else:
                into = "none" if what == "baton" else gun
                self.guns[into] = self.guns.get(into, 0) + 1

    def earn(self, foes, gun: str) -> None:
        got = sum(tables()[0].get(em, 0) for em in foes) if self.price else 0   # no shop: kills pay nothing
        self.bp, self.earned = self.bp + got, self.earned + got
        if self.plan in ("heal", "shot", "mix"):
            return self.buy_mixed(gun)
        if self.plan.startswith("mod"):
            for key, line in self.lines.items():
                while self.ranks[key] < len(line):
                    if self.bp < line[self.ranks[key]][0]:
                        return                                          # saves up for it
                    self.bp -= line[self.ranks[key]][0]
                    self.ranks[key] += 1
        early = self.plan.startswith("starter") and self.at < 3
        if self.plan in ("none", "mod") or (self.plan == "starter" and not early) or not self.price:
            return
        into = "none" if self.plan == "baton" else "handgun" if early or self.plan == "handgun" else gun
        if into == "none" and self.plan not in ("baton", "hand", "mod+hand", "starter+"):
            return
        price = self.melee if into == "none" else self.price
        if price:
            self.guns[into] = self.guns.get(into, 0) + self.bp // price
            self.bp %= price


STYLES = ("fight", "melee", "avoid")


def plans_for(preset: str, style: str) -> tuple:
    if not tables()[1][preset]:
        return ("none",)                                                # no shop
    return tuple(p for p in PLANS if p != "baton" or style == "melee")


def held_report(presets: list, trials: int, seed: int, shared: bool) -> None:
    """What a player who spends on the gun in hand holds at each stage's end, against BP_HELD."""
    print("\nPoints held at each stage's end, fight style, the gun-in-hand plan (handgun / best gun):")
    for p in presets:
        if p.name not in dc.BP_HELD:
            continue
        wallets = []
        d = replace(dc.DESIGNS[p.name], band=dc.BANDS[p.name],
                    bp_plan=functools.partial(Wallet, "hand", shared=shared, sink=wallets))
        for sc in dc.MAIN:
            dc.play(p, d, sc, "fight", trials, seed, .75)
        stages = sorted({st for w in wallets for st in w.held()})
        hg = [statistics.mean(w.held().get(st, {}).get("handgun", 0) for w in wallets) for st in stages]
        best = [statistics.mean(max((n for g, n in w.held().get(st, {}).items() if g != "none"), default=0)
                                for w in wallets) for st in stages]
        print(f"  {p.name:<14} handgun {','.join(str(round(x)) for x in hg):<22} best gun "
              f"{','.join(str(round(x)) for x in best):<22} BP_HELD {','.join(map(str, dc.BP_HELD[p.name]))}")
    print("  RPG Balanced's BP_HELD is the handgun row; Survival Hard's is set half way to the old guess on purpose")


def spread_of(rs: list, trials: int) -> float:
    """90% range of the mean "deaths after stage 1" over the scenarios: judge a 0.10 target with it, and run more
    trials (100+) when the range crosses the target."""
    if trials < 2:
        return 0.0
    se = (sum(r["late_sd"] ** 2 / trials for r in rs)) ** 0.5 / len(rs)
    return 1.645 * se


def lost_text(rs: list) -> str:
    lost = {}
    for r in rs:
        for k, v in r["lost"].items():
            lost[k] = lost.get(k, 0) + v / len(rs)
    return " ".join(f"{k} {v:.2f}" for k, v in sorted(lost.items(), key=lambda kv: -kv[1])[:4] if v >= .03)


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--trials", type=int, default=60)
    ap.add_argument("--seed", type=int, default=42)
    ap.add_argument("--shared", action="store_true", help="gun Attack points count on every gun")
    ap.add_argument("--rooms", action="store_true", help="the rooms each plan loses most")
    ap.add_argument("--held", action="store_true", help="the points the gun in hand holds, beside BP_HELD")
    ap.add_argument("--overhaul-scale", default="", metavar="RPG=1.5,Hard=2.25",
                    help="multiply the Overhaul's prices for presets whose name holds each key")
    ap.add_argument("--no-recovery", action="store_true", help="every fight at full life, no herbs (the old model)")
    args = ap.parse_args()
    presets = [dc.with_hp_cut(p) for p in pc.parse_presets(pc.TUNING_C.read_text(encoding="utf-8"))]
    for part in filter(None, args.overhaul_scale.split(",")):
        key, val = part.split("=")
        OVERHAUL_SCALE.update({p.name: float(val) for p in presets if key in p.name})
    print(f"Overhaul prices {overhaul_prices()[1]}" + (f", scaled {OVERHAUL_SCALE}" if OVERHAUL_SCALE
                                                      else ", at each preset's upgrade_price"))
    for p in presets:
        steps, cost = bag_cost(p.name)
        heal = ", ".join(str(c) for c, _ in dict(lines(p.name))["heal"])
        print(f"  {p.name}: Heal {heal}; the whole bag ({steps} steps to {BAG_START + steps}) {cost:,} BP")
    print("Life carries between rooms and found herbs and sprays are spent (counts from the disc scan, "
          "--find-rate share found)" if not args.no_recovery else "Every fight at full life, no herbs")
    jobs = {}
    with ProcessPoolExecutor(max_workers=6) as pool:
        for p in presets:
            for style in STYLES:
                for plan in plans_for(p.name, style):
                    d = replace(dc.DESIGNS[p.name], band=dc.BANDS[p.name], recovery=not args.no_recovery,
                                bp_plan=functools.partial(Wallet, plan, shared=args.shared))
                    for sc in dc.MAIN:
                        jobs[p.name, style, plan, sc] = pool.submit(dc.play, p, d, sc, style, args.trials, args.seed, .75)
        done = {k: f.result() for k, f in jobs.items()}
    if args.shared:
        print("Gun Attack points shared by every gun (--shared)")
    for p in presets:
        for style in STYLES:
            rows = {plan: [done[p.name, style, plan, sc] for sc in dc.MAIN] for plan in plans_for(p.name, style)}
            print(f"\n{p.name}, {style}: {statistics.mean(r['earned'] for r in rows['none']):.0f} BP earned a playthrough")
            print(f"  {'plan':<10} {'after stage 1':>15} {'stage 1':>7} {'bosses':>6} {'herbs':>5} {'hurt':>5} {'min':>4}")
            for plan, rs in rows.items():
                late, first, boss, items, taken, mins = (statistics.mean(r[k] for r in rs) for k in
                                                         ("late", "st1", "boss_lost", "items", "taken", "minutes"))
                print(f"  {plan:<10} {late:5.2f} ±{spread_of(rs, args.trials):4.2f}     {first:5.2f} {boss:6.2f} "
                      f"{items:5.1f} {taken / 100:5.1f} {mins:4.0f}   {PLANS[plan]}")
                if args.rooms:
                    print(f"  {'':<10} lost most: {lost_text(rs) or '-'}")
            for line in dc.others_lines(rows["none"]):
                print(f"  {line}")
    if args.held:
        held_report(presets, max(10, args.trials // 2), args.seed, args.shared)


if __name__ == "__main__":
    main()
