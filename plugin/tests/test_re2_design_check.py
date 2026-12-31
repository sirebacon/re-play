"""plugin/tools/sims/re2_design_check.py models the inventory and drops design the way the design doc says (no disc needed)."""
import os
import sys
import unittest
from dataclasses import replace

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "tools", "sims"))
import re2_balance_sim as sim  # noqa: E402
import re2_design_check as d  # noqa: E402
import re2_preset_check as pc  # noqa: E402
import re2_bp_check as bc  # noqa: E402
import re2_partner_check as partner  # noqa: E402

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "tools", "audit"))
import re_play_rdt_audit as audit  # noqa: E402


def presets():
    return {p.name: p for p in pc.parse_presets(pc.TUNING_C.read_text(encoding="utf-8"))}


class Presets(unittest.TestCase):
    def test_presets_read_from_re2_game_pack(self):
        # the game-pack move once broke this parse; every design preset must be found in the C table
        found = presets()
        self.assertEqual(set(found), set(d.DESIGNS))
        self.assertEqual(found["Classic RE2"].hp[0], 1.0)

    def test_classic_gets_no_drops_and_no_band(self):
        self.assertEqual(d.DESIGNS["Classic RE2"].drop_per_kill, 0)
        self.assertIsNone(d.BANDS["Classic RE2"])
        r = d.play(presets()["Classic RE2"], d.DESIGNS["Classic RE2"], "leon_a", "fight", 3, 1, 0.75)
        self.assertEqual(r["drops"], 0)

    def test_rpg_drops_are_rare(self):
        r = d.play(presets()["RPG Balanced"], d.DESIGNS["RPG Balanced"], "leon_a", "fight", 10, 1, 0.75)
        self.assertGreater(r["drops"], 0)
        found = sum(f for _, f, _ in r["ammo"].values())
        self.assertLess(r["drops"], 0.1 * found)


class Cap(unittest.TestCase):
    def test_sim_cap_matches_the_game(self):
        # the C side (pe_re_tuning_re2.c ammo_cap_slots, generated Item_max) and the sim must agree
        import re
        tuning = pc.TUNING_C.read_text(encoding="utf-8")
        slots = {m.group(1): int(re.search(r"\.ammo_cap_slots = (\d+)", m.group(2)).group(1))
                 for m in re.finditer(r'\.preset = "([^"]+)"(.*?)(?=\.preset = "|\Z)', tuning, re.S)}
        for name, design in d.DESIGNS.items():
            self.assertEqual(slots[name], design.cap_mult, name)
        header = (pc.TUNING_C.parent / "pe_re2_decomp.h").read_text(encoding="utf-8")
        body = re.search(r"#define PE_RE2_ITEM_MAX \{(.*?)\}", header, re.S).group(1)
        item_max = [int(v) for v in re.findall(r"\d+", body)]
        ids = {"handgun": 0x14, "shotgun": 0x15, "magnum": 0x16, "grenade": 0x18, "smg": 0x1B, "spark": 0x1C, "bolts": 0x1D}
        for kind, item in ids.items():
            self.assertEqual(item_max[item], d.RE2_ITEM_MAX[kind], kind)

    def test_sim_baton_matches_the_game(self):
        # pe_re_tuning_re2.c melee_attack is the sim's club Attack times baton_scale, preset by preset
        import re
        tuning = pc.TUNING_C.read_text(encoding="utf-8")
        attack = {m.group(1): int(re.search(r"\.melee_attack = (\d+)", m.group(2)).group(1))
                  for m in re.finditer(r'\.preset = "([^"]+)"(.*?)(?=\.preset = "|\Z)', tuning, re.S)}
        club = next(w for w in d.sim.WEAPONS if w.ammo_type == "none")
        for name, design in d.DESIGNS.items():
            self.assertEqual(attack[name], max(1, round(club.base_atk * design.baton_scale)), name)

    def test_pickup_over_the_cap_stays_behind_whole(self):
        ammo, bank = {"handgun": 245}, {}
        self.assertEqual(d.add_ammo(ammo, bank, "handgun", 15, 250), 0)
        self.assertEqual((ammo["handgun"], bank["handgun"]), (245, 15))
        self.assertEqual(d.add_ammo(ammo, bank, "handgun", 5, 250), 5)
        self.assertEqual(d.add_ammo(ammo, bank, "handgun", 15, None), 15)

    def test_trip_back_fetches_up_to_the_cap(self):
        ammo, bank = {"handgun": 200}, {"handgun": 90}
        d.refill(ammo, bank, {"handgun": 250})
        self.assertEqual((ammo["handgun"], bank["handgun"]), (250, 40))

    def test_tight_cap_leaves_rounds_behind(self):
        p = presets()["Classic RE2"]
        tight = d.play(p, d.DESIGNS["Classic RE2"], "leon_a", "melee", 3, 1, 0.75)
        loose = d.play(p, replace(d.DESIGNS["Classic RE2"], cap_mult=None), "leon_a", "melee", 3, 1, 0.75)
        self.assertGreater(tight["behind"], 0)
        self.assertEqual(loose["behind"], 0)


class Band(unittest.TestCase):
    band = d.BANDS["RPG Balanced"]

    def test_inside_the_band_changes_nothing(self):
        self.assertEqual(d.band_effect(self.band, 13, 13.0), (1.0, 1.0))
        self.assertEqual(d.band_effect(self.band, 16, 13.0), (1.0, 1.0))
        self.assertEqual(d.band_effect(None, 1, 30.0), (1.0, 1.0))

    def test_lower_half_only(self):
        # Chris chose the band's lower half (doc 13.4): HP drops below it, nothing rises above, no catch-up EXP
        self.assertEqual(d.band_effect(self.band, 40, 13.0), (1.0, 1.0))
        hp, exp = d.band_effect(self.band, 6, 13.0)
        self.assertLess(hp, 1.0)
        self.assertEqual(exp, 1.0)
        self.assertGreaterEqual(d.band_effect(self.band, 1, 40.0)[0], 1.0 - self.band.down_cap)

    def test_game_band_matches_the_sim(self):
        # pe_re_tuning_re2.c band_width/band_step_pct/band_cap_pct and expected_level against BANDS and LEVELS
        levels = pc.TARGETS["RPG Balanced"]["levels"]
        for name, p in presets().items():
            band = d.BANDS[name]
            if band is None:
                self.assertEqual((p.band, p.expected_level), ((), ()), name)
                continue
            self.assertEqual(p.band, (band.width, round(band.down_step * 100), round(band.down_cap * 100)), name)
            self.assertEqual(p.expected_level, tuple(levels[min(i, len(levels) - 1)] for i in range(8)), name)

    def test_game_hp_cut_is_the_bp_held_compensation(self):
        # pe_re_tuning_re2.c hp_cut is upgrade_compensation with the points BP_HELD says the gun in hand holds
        # (doc 13.4); Classic none
        ps = presets()
        self.assertEqual(ps["Classic RE2"].hp_cut, (1.0,) * 8)
        for name in ("RPG Balanced", "Survival Hard"):
            self.assertEqual(ps[name].hp_cut, d.game_hp_cut(name), name)
        # from stage 5 Hard keeps more of its enemies' life than RPG, as its points cost more and it should stay hard
        self.assertTrue(all(h > r for h, r in zip(ps["Survival Hard"].hp_cut[4:], ps["RPG Balanced"].hp_cut[4:])))
        self.assertEqual(d.with_hp_cut(ps["Classic RE2"]), ps["Classic RE2"])
        self.assertLess(d.with_hp_cut(ps["RPG Balanced"]).boss_hp[5], ps["RPG Balanced"].boss_hp[5])

    def test_expected_level_follows_the_preset(self):
        self.assertIsNone(d.expected_level("Classic RE2", 3, 0.5))
        self.assertEqual(d.expected_level("RPG Balanced", 2, 1.0), pc.TARGETS["RPG Balanced"]["levels"][1])


class Styles(unittest.TestCase):
    def test_avoid_route_has_fewer_fights_and_keeps_bosses(self):
        enemies = sim.build_enemy_table(sim.parse_re2_life())
        rooms = {e.room: e for e in sim.ENCOUNTERS}
        full, avoid = d.route("leon_a", "fight"), d.route("leon_a", "avoid")
        count = lambda r: sum(n for rows in r.values() for _, n in rows)  # noqa: E731
        self.assertLess(count(avoid), count(full))
        bosses = lambda r: sorted(room for rows in r.values() for room, _ in rows  # noqa: E731
                                  if any(enemies[em].boss for em in rooms[room].initial_foes))
        self.assertEqual(bosses(avoid), bosses(full))

    def test_melee_saves_ammo(self):
        p = presets()["RPG Balanced"]
        gun = d.play(p, d.DESIGNS["RPG Balanced"], "leon_a", "fight", 3, 1, 0.75)
        club = d.play(p, d.DESIGNS["RPG Balanced"], "leon_a", "melee", 3, 1, 0.75)
        self.assertEqual(gun["club"], 0)
        self.assertGreater(club["club"], 0)
        self.assertLess(club["ammo"]["handgun"][0], gun["ammo"]["handgun"][0])


class Parts(unittest.TestCase):
    def test_parts_only_help_leon(self):
        p, base = presets()["RPG Balanced"], d.DESIGNS["RPG Balanced"]
        for sc, helps in (("leon_a", True), ("claire_a", False)):
            with_parts = d.play(p, base, sc, "fight", 4, 7, 0.75)
            without = d.play(p, replace(base, parts=False), sc, "fight", 4, 7, 0.75)
            if helps:
                self.assertNotEqual(with_parts, without)
            else:
                self.assertEqual(with_parts, without)

    def test_bp_points_go_to_the_weapon_they_were_bought_for(self):
        p, base = presets()["RPG Balanced"], d.DESIGNS["RPG Balanced"]
        plain = d.play(p, base, "leon_a", "fight", 3, 5, 0.75)
        baton = d.play(p, replace(base, bp_baton=(30,)), "leon_a", "fight", 3, 5, 0.75)
        guns = d.play(p, replace(base, bp_attack=(30,)), "leon_a", "fight", 3, 5, 0.75)
        self.assertEqual(plain, baton)          # the fight style never swings the baton
        self.assertLess(guns["ammo"]["handgun"][0], plain["ammo"]["handgun"][0])
        melee = d.play(p, base, "leon_a", "melee", 3, 5, 0.75)
        strong = d.play(p, replace(base, bp_baton=(30,)), "leon_a", "melee", 3, 5, 0.75)
        self.assertLess(strong["club"], melee["club"])

    def test_bp_shrinks_the_hp_cut(self):
        full, half = d.upgrade_compensation(), d.upgrade_compensation(bp=(2, 5, 9, 14, 20, 27, 32))
        self.assertTrue(all(f <= h <= 1.0 for f, h in zip(full, half)))
        self.assertLess(full[3], half[3])
        self.assertEqual(d.upgrade_compensation(bp=(999,) * 8), (1.0,) * 8)

    def test_compensation_lowers_rpg_hp_and_keeps_classic(self):
        f = d.upgrade_compensation()
        self.assertTrue(all(0 < k <= 1 for k in f))
        self.assertEqual(list(f), sorted(f, reverse=True))
        ps = presets()
        self.assertEqual(d.compensate(ps["Classic RE2"]), ps["Classic RE2"])
        self.assertLess(d.compensate(ps["RPG Balanced"]).hp[3], ps["RPG Balanced"].hp[3])


class Wallet(unittest.TestCase):
    """re2_bp_check.py's BP: earned kill by kill, spent by a plan at the preset's prices."""

    def test_prices_come_from_the_presets(self):
        _, gun, baton, upgrades, bag = bc.tables()
        self.assertEqual((gun["Classic RE2"], gun["RPG Balanced"], gun["Survival Hard"]), (0, 100, 150))
        self.assertEqual((baton["Classic RE2"], baton["RPG Balanced"], baton["Survival Hard"]), (0, 50, 75))
        self.assertEqual((upgrades["Classic RE2"], upgrades["RPG Balanced"], upgrades["Survival Hard"]),
                         ({}, {"heal": 200}, {"heal": 300}))
        self.assertEqual((bag["RPG Balanced"], bag["Survival Hard"]), ((300, 100, 20), (450, 150, 16)))

    def test_the_bag_costs_more_each_step(self):
        # 300 + 400 + ... + 1,200 on RPG; 450 + 600 + ... + 1,200 on Hard; Classic has no shop
        self.assertEqual((bc.bag_cost("RPG Balanced"), bc.bag_cost("Survival Hard"), bc.bag_cost("Classic RE2")),
                         ((10, 7500), (6, 4950), (0, 0)))

    def test_baton_points_cost_the_melee_price(self):
        w = bc.Wallet("baton", "RPG Balanced")
        w.earn((0x10,) * 25, "handgun")                     # 25 zombies, 300 BP
        self.assertEqual((w.points("none"), w.points("handgun"), w.bp), (6, 0, 0))
        hand = bc.Wallet("hand", "RPG Balanced")
        hand.earn((0x10,) * 25, "none")                     # swinging the baton: the gun in hand is the baton
        self.assertEqual(hand.points("none"), 6)

    def test_points_stay_on_their_gun_unless_shared(self):
        for shared, magnum in ((False, 0), (True, 3)):
            w = bc.Wallet("hand", "RPG Balanced", shared=shared)
            w.earn((0x10,) * 25, "handgun")
            self.assertEqual((w.points("handgun"), w.points("magnum"), w.points("none")), (3, magnum, 0))

    def test_held_keeps_each_stage(self):
        sink = []
        w = bc.Wallet("hand", "RPG Balanced", sink=sink)
        w.earn((0x10,) * 9, "handgun")
        w.stage(2)
        w.earn((0x10,) * 9, "handgun")
        self.assertIs(sink[0], w)
        self.assertEqual(w.held(), {1: {"handgun": 1}, 2: {"handgun": 2}})

    def test_classic_kills_pay_nothing(self):
        w = bc.Wallet("hand", "Classic RE2")
        w.earn((0x10, 0x30), "handgun")
        self.assertEqual((w.earned, w.points("handgun")), (0, 0))

    def test_spread_plans_buy_what_they_say(self):
        heal = bc.Wallet("heal", "RPG Balanced")
        heal.earn((0x10,) * 100, "handgun")                 # 1,200 BP: Heal costs 300 and 500 at RPG's 200%
        self.assertEqual((heal.ranks, heal.points("handgun"), heal.bp), ({"heal": 2, "shot": 0}, 0, 400))
        mix = bc.Wallet("mix", "RPG Balanced")
        mix.earn((0x10,) * 100, "handgun")
        self.assertTrue(mix.ranks["heal"] and mix.ranks["shot"] and mix.points("handgun"))

    def test_overhaul_scale_raises_its_prices(self):
        bc.OVERHAUL_SCALE["Survival Hard"] = 2.0
        try:
            w = bc.Wallet("heal", "Survival Hard")
            self.assertEqual(w.offers("handgun")["heal"], 2 * bc.overhaul_prices()[0]["heal"][0])
        finally:
            bc.OVERHAUL_SCALE.clear()
        # with no --overhaul-scale, each preset's own upgrade_price: Heal three times on Hard, Energy Shot as is
        self.assertEqual(bc.Wallet("heal", "Survival Hard").offers("handgun")["heal"], 3 * bc.overhaul_prices()[0]["heal"][0])
        self.assertEqual(bc.Wallet("shot", "Survival Hard").offers("handgun")["shot"], bc.overhaul_prices()[0]["energy_shot"][0])

    def test_the_copied_overhaul_prices_match_the_kit(self):
        prices, where = bc.overhaul_prices()
        if not where.startswith("read"):
            self.skipTest("no kit: " + where)
        self.assertEqual(prices, bc.COPIED_PRICES)


class Partners(unittest.TestCase):
    """Ada's and Sherry's rooms are theirs: nothing in them is Aya's (re2_partner_check.py)."""
    def test_their_things_match_the_game(self):
        import re
        text = (pc.TUNING_C.parent / "pe_re_game_re2.c").read_text(encoding="utf-8")
        held = {who: {int(i, 16): int(n) for i, n in re.findall(r"\{(0x\w+), (\d+)\}", row)}
                for who, row in re.findall(r"k_(ada|sherry)\[\] = \{(.*?)\};?(?=, k_|;|\n)", text)}
        loaded = int(re.search(r'"player/ada", 0x41, \{0x03, (\d+), 0x14', text)[1])
        self.assertEqual(partner.ADA.rounds, loaded + held["ada"][0x14])
        for who, p in (("ada", partner.ADA), ("sherry", partner.SHERRY)):
            self.assertEqual(held[who][0x23], len(p.kit), who)             # First Aid Sprays
        self.assertRegex(text, r'"player/sherry", 0x45, \{0\}')            # no weapon: she runs
        self.assertEqual(partner.SHERRY.rounds, 0)

    def test_each_scenario_has_the_right_one(self):
        for sc, parts in partner.PARTS.items():
            who = {"leon": {"Ada"}, "clai": {"Sherry"}, "hunk": set()}[sc[:4]]
            self.assertEqual({p.who.name for p in parts}, who, sc)
        self.assertFalse(set(partner.ROOMS) & {e.room for e in sim.ENCOUNTERS})

    def test_only_their_kills_and_pickups_reach_aya(self):
        # Take away what their kills pay and what they pick up, and her game is the same with and without them
        p, base = presets()["Classic RE2"], d.DESIGNS["Classic RE2"]
        real_play, real_parts = partner.play_part, partner.parts_of
        partner.play_part = lambda *a, **k: {**real_play(*a, **k), "beaten": []}
        partner.parts_of = lambda *a: [replace(x, reach=()) for x in real_parts(*a)]
        try:
            on, off = (d.play(p, replace(base, partners=x), "leon_b", "fight", 3, 1, 0.75) for x in (True, False))
        finally:
            partner.play_part, partner.parts_of = real_play, real_parts
        self.assertEqual(on.pop("others")["Ada"]["fights"], 2)
        self.assertEqual(off.pop("others"), {})
        self.assertEqual(on, off)

    def test_what_they_pick_up_is_not_ayas(self):
        seen, real = [], d.add_recovery
        d.add_recovery = lambda kit, loose, found: (seen.append(found.get("spray", 0)), real(kit, loose, found))
        try:
            for on in (True, False):
                d.play(presets()["Classic RE2"], replace(d.DESIGNS["Classic RE2"], partners=on), "leon_a", "avoid", 1, 1, 1.0)
        finally:
            d.add_recovery = real
        self.assertEqual(seen[7 + 3] - seen[3], 2)                         # stage 4: the two sprays of 4-10

    def test_sherry_runs_and_ada_runs_when_out_of_rounds(self):
        import random
        enemies, rules, p = sim.build_enemy_table(sim.parse_re2_life()), sim.parse_re2_rules(), presets()["RPG Balanced"]
        run = lambda part: partner.play_part(part, p, 18, 1.0, enemies, rules, random.Random(3))  # noqa: E731
        s = run(partner.PARTS["claire_a"][0])
        self.assertEqual((s["ran"], s["rounds"], s["beaten"]), (1, 0, []))
        a = run(replace(partner.PARTS["leon_a"][0], who=replace(partner.ADA, rounds=2)))
        self.assertEqual((a["ran"], a["rounds"]), (1, 2))
        a = run(partner.PARTS["leon_a"][0])
        self.assertLessEqual(a["rounds"], partner.ADA.rounds)


class Recovery(unittest.TestCase):
    """Life carried between rooms, and the herbs and sprays she finds (re2_design_check.py)."""

    def test_herbs_mix_the_way_a_player_mixes_them(self):
        kit, loose = [], {}
        d.add_recovery(kit, loose, {"green": 2, "red": 1, "spray": 1})
        self.assertEqual(sorted(kit), [0.25, 1.0, 1.0])
        d.add_recovery(kit, loose, {"red": 1})
        self.assertEqual(loose["red"], 1)                   # a Red waits for a Green
        d.add_recovery(kit, loose, {"green": 1})
        self.assertEqual(sorted(kit), [0.25, 1.0, 1.0, 1.0])
        kit, loose = [], {}
        d.add_recovery(kit, loose, {"green": 5})            # G+G+G, then G+G
        self.assertEqual(sorted(kit), [0.5, 1.0])
        kit, loose = [], {}
        d.add_recovery(kit, loose, {"blue": 2, "gb": 1, "ggb": 1, "grb": 1, "gg": 1})
        self.assertEqual((sorted(kit), loose["blue"]), ([0.25, 0.5, 0.5, 1.0], 2))   # Blue changes no healing

    def test_field_heal_uses_the_smallest_item_that_does(self):
        kit = [0.25, 0.5, 1.0]
        life, used = d.field_heal(0.3, kit)
        self.assertEqual((life, used, kit), (0.8, 1, [0.25, 1.0]))
        self.assertEqual(d.field_heal(0.9, kit), (0.9, 0))

    def test_she_walks_in_hurt_and_uses_her_items(self):
        enemies, rules = sim.build_enemy_table(sim.parse_re2_life()), sim.parse_re2_rules()
        enc = next(e for e in sim.ENCOUNTERS if e.room == "3-00")
        band, gun = pc.band_at(7, 3), next(w for w in sim.WEAPONS if w.ammo_type == "handgun")
        hurt = [sim.simulate_encounter(enc, enemies, gun, band, rules, 1, s, start_hp=0.2, use_pe_heal=False)
                for s in range(30)]
        whole = [sim.simulate_encounter(enc, enemies, gun, band, rules, 1, s, use_pe_heal=False) for s in range(30)]
        self.assertGreater(sum(r["death_pct"] for r in hurt), sum(r["death_pct"] for r in whole))
        kit = [1.0] * 10
        sim.simulate_encounter(enc, enemies, gun, band, rules, 1, 1, start_hp=0.2, use_pe_heal=False, kit=kit)
        self.assertLess(len(kit), 10)

    def test_recovery_scan_reads_the_room_names(self):
        from collections import Counter
        got = audit.recovery_by_stage({"x:PL0/RDT/ROOM1030.RDT": Counter({0x26: 2, 0x23: 1, 0x10: 5}),
                                       "ROOM20A1.RDT": Counter({0x27: 1}), "ROOMX.RDT": Counter({0x26: 1})})
        self.assertEqual({k: v for k, v in got["leon"][1].items() if v}, {"green": 2, "spray": 1})
        self.assertEqual(set(got["leon"][1]), set(audit.RECOVERY_IDS.values()))
        self.assertEqual(got["claire"][2]["red"], 1)

    def test_player_scan_marks_the_partners_side_of_an_if(self):
        import struct
        cmp_ = bytes([0x23, 0]) + struct.pack("<Hh", audit.SUB_PLAYER_VAR, 0x0E)      # Change_player == Ada
        spray, green = bytearray(22), bytearray(22)
        spray[0] = green[0] = 0x4E
        struct.pack_into("<H", spray, 14, 0x23)
        struct.pack_into("<H", green, 14, 0x26)
        door = bytearray(32)
        door[0], door[22], door[23] = 0x3B, 2, 0x0A
        else_ = bytes([0x07, 0]) + struct.pack("<H", 4 + len(green))
        body = cmp_ + bytes(spray) + else_
        code = bytes([0x06, 0]) + struct.pack("<H", len(body)) + body + bytes(green) + bytes(door)
        code += bytes([0x24, audit.SUB_PLAYER_VAR]) + struct.pack("<h", 0) + bytes([0x01])
        got = audit.walk_players(struct.pack("<H", 2) + code)
        self.assertEqual(got["items"], [("spray", "p"), ("green", "a")])
        self.assertEqual((got["saves"], got["doors"]), ([0], [(2, 0x0A)]))
        self.assertEqual(audit.players_report({"x:PL0/RDT/ROOM2050.RDT": got}),
                         ["L 2-05 sv:0 c:1 it:spray@p,green@a dr:3-0A"])

    def test_a_pickup_placed_twice_counts_once(self):
        # Rooms 2-0E and 6-15 place one spray twice, with the same pickup flag
        import struct
        put = lambda flag: bytes([0x4E]) + bytes(13) + struct.pack("<3H", 0x23, 1, flag) + bytes(2)  # noqa: E731
        got = audit.walk_players(struct.pack("<H", 2) + put(0x6E) + put(0x6E) + put(0x37) + bytes([1, 0]))
        self.assertEqual(got["picks"], {(0x6E, 0x23), (0x37, 0x23)})

    def test_player_scan_reads_the_players_own_id(self):
        # Ifel_ck, Member_cmp (member 6 is not 14, Ada), a First Aid Spray placed for the player herself
        import struct
        item = bytes([0x4E]) + bytes(13) + struct.pack("<H", 0x23) + bytes(6)
        code = bytes([0x06, 0]) + struct.pack("<H", 6 + len(item)) + bytes([0x3E, 0, 6, 5]) + struct.pack("<h", 14) + item
        got = audit.walk_players(struct.pack("<H", 2) + code + bytes([1, 0]))
        self.assertEqual((got["items"], got["conds"]), ([("spray", "a")], 1))

    def test_the_range_shrinks_with_more_runs(self):
        rs = [{"late_sd": 0.5}] * 4
        self.assertGreater(bc.spread_of(rs, 10), bc.spread_of(rs, 100))


if __name__ == "__main__":
    unittest.main()
