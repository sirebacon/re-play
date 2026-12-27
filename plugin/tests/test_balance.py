#!/usr/bin/env python3
"""tools/balance without a game: the sums, the flags, RE2's tables, and the way round walls and enemies."""
import sys, tempfile
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools/balance"))
import balance, play


def tried(how, result, **more):
    return {"name": "a", "how": how, "try": 0, "result": result, "shots": 6, "mains": 1, "blows": [0.1], "landed": [0.1], "seconds": 9,
            "lost": 0.1, "caught": 0, **more}


# RE2's tables: weapon 2's word packs 16 near, 10 in the middle; lives of 20 and 25 take 2 and 3
with tempfile.TemporaryDirectory() as d:
    (Path(d) / "PL_WEP.C").write_text("ATTACK_WEAPON_EM Em10_damage_tbl[19] =\n{\n    { 0x00000003, 0x0 }, // 0 //\n    { 0x%08X, 0x1 }, // 1 //\n};\n" % (16 | 10 << 10))
    (Path(d) / "EM10.C").write_text("static USHORT Em10_life[2] =\n{\n    0x14,    // 0 //\n    25       // 1 //\n};\n")
    assert balance.re2_shots(d, "EM10", "starter") == 2.5
assert balance.re2_shots("", "EM10", "starter") is None

good = balance.sums([tried("fight", "won"), tried("fight", "won", shots=8), tried("pass", "past", lost=0)])["a"]
assert good["shots"] == 7 and good["won"] == 2 and good["past"] == 1
assert balance.flags(good, 6) == []
assert "7.0 shots a kill, RE2 3.0" in balance.flags(good, 3)[0]
assert balance.flags(good, 12)[0].startswith("EASY")
bad = balance.sums([tried("fight", "died", lost=1, mains=0, blows=[0.4], landed=[0.1]), tried("pass", "not past", lost=0.6), tried("fight", "error", why="x")])["a"]
said = " / ".join(balance.flags(bad, 6))
for part in ("Aya died in 1 of 1", "a blow takes 40%, RE2 10%", "got past in 0 of 1", "CHECK: fight: error x"): assert part in said, (part, said)
assert balance.changes(good, good) == []
assert any(s.startswith("HARDER") for s in balance.changes(bad, good)) and any(s.startswith("EASIER") for s in balance.changes(good, bad))

# round a wall, wide of an enemy, and no way through a closed ring
wall = {(2, z) for z in range(-3, 4)}
line = play.way((0, 0), (4, 0), wall)
assert line[0] == (0, 0) and line[-1] == (4, 0) and not wall & set(line)
assert (4, 0) not in play.way((0, 0), (8, 0), set(), [(4 * play.CELL, 0)])
ring = {(x, z) for x in range(-2, 3) for z in range(-2, 3) if max(abs(x), abs(z)) == 2}
assert play.way((0, 0), (6, 0), ring) is None

rows = play.fights()
assert all(set(f) == set(play.FIELDS) and f["gun"] in play.PE_GUN and f["save"] in play.known() for f in rows)
print("balance ok:", len(rows), "fights")
