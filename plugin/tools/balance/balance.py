#!/usr/bin/env python3
"""How hard RE-Play's fights are, measured in the game and set beside RE2's own numbers.

    balance.py play [NAME ...] [--tries N] [--how fight,pass]   play them, four at a time, and report
    balance.py report                                           the last run again
    balance.py keep                                             make the last run the one later runs are compared with
    balance.py learn [NAME ...]                                 find the ways through rooms new to fights.tsv

What it needs, and what the numbers mean: README.md beside this file.
"""
import argparse, json, math, os, re, statistics, subprocess, sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.dont_write_bytecode = True
sys.path.insert(0, str(HERE))
import play

BASE = HERE / "baseline.jsonl"
WEAPON = {"starter": 2, "handgun": 2, "shotgun": 7, "magnum": 5}         # RE2's weapon numbers; her own pistol is held to its handgun
AT_ONCE = 4


# ---- RE2's own numbers, read from its source where that is: never kept here ----
def table(text, name):
    m = re.search(re.escape(name) + r"\[\d+\]\s*=\s*\{(.*?)\n\};", text, re.S)
    return re.sub(r"//.*", "", m.group(1)) if m else None


def re2_shots(bio2, enemy, gun):
    """Shots RE2 needs on that enemy from its middle distance: over the lives it deals out, the mean."""
    if not bio2: return None
    damage = table((Path(bio2) / "PL_WEP.C").read_text(errors="replace"), f"Em{enemy[2:].lower()}_damage_tbl")
    if not damage: return None
    word = int(re.findall(r"\{\s*(0x[0-9A-Fa-f]+)", damage)[WEAPON[gun] - 1], 16)
    hit = word >> 10 & 0x3FF                                             # (10 bits each: near, middle, far)
    lives = table((Path(bio2) / f"{enemy}.C").read_text(errors="replace"), f"Em{enemy[2:].lower()}_life")
    lives = [int(v, 0) for v in re.findall(r"0x[0-9A-Fa-f]+|\d+", lives)] if lives else [10]        # (EM21.C: a crow has 10)
    return statistics.mean(math.ceil(v / hit) for v in lives) if hit else None


# ---- a room's tries, put together ----
def middle(values): return statistics.median(values) if values else None


def sums(rows):
    """name -> its figures."""
    out = {}
    for name in dict.fromkeys(r["name"] for r in rows):
        mine = [r for r in rows if r["name"] == name]
        fought = [r for r in mine if r["how"] == "fight" and r["result"] in ("won", "died", "timeout")]
        ran = [r for r in mine if r["how"] == "pass" and r["result"] in ("past", "not past", "died")]
        blows, landed = [b for r in fought for b in r["blows"]], [b for r in fought for b in r.get("landed", []) if b > 0]
        kills = sum(r["mains"] for r in fought)
        out[name] = {
            "fights": len(fought), "won": sum(r["result"] == "won" for r in fought), "died": sum(r["result"] == "died" for r in fought),
            "shots": sum(r["shots"] for r in fought) / kills if kills else None, "seconds": middle([r["seconds"] for r in fought if r["result"] == "won"]),
            "lost": middle([r["lost"] for r in fought]), "blow": statistics.mean(blows) if blows else None,
            "re2_blow": statistics.mean(landed) if landed else None,
            "runs": len(ran), "past": sum(r["result"] == "past" for r in ran), "run_lost": middle([r["lost"] for r in ran]),
            "caught": statistics.mean([r["caught"] for r in ran]) if ran else None,
            "bad": [f"{r['how']}: {r['result']}{' ' + r['why'] if r.get('why') else ''}" for r in mine if r not in fought and r not in ran]}
    return out


def flags(f, re2):
    """What stands out, in words: too hard first."""
    say = []
    if f["fights"]:
        if f["died"] * 2 >= f["fights"]: say.append(f"HARD: Aya died in {f['died']} of {f['fights']}")
        elif f["lost"] is not None and f["lost"] > 0.5: say.append(f"HARD: costs {f['lost']:.0%} of her life")
        if re2 and f["shots"]:
            if f["shots"] > re2 * 1.5: say.append(f"HARD: {f['shots']:.1f} shots a kill, RE2 {re2:.1f}")
            if f["shots"] < re2 / 1.5: say.append(f"EASY: {f['shots']:.1f} shots a kill, RE2 {re2:.1f}")
        if f["blow"] and f["re2_blow"] and f["blow"] > f["re2_blow"] * 1.5: say.append(f"HARD: a blow takes {f['blow']:.0%}, RE2 {f['re2_blow']:.0%}")
        if f["won"] + f["died"] < f["fights"]: say.append(f"CHECK: {f['fights'] - f['won'] - f['died']} not over in {play.FIGHT_SECONDS} s")
    if f["runs"]:
        if f["past"] * 2 < f["runs"]: say.append(f"HARD: got past in {f['past']} of {f['runs']}")
        elif f["run_lost"] > 0.3: say.append(f"HARD: running past costs {f['run_lost']:.0%}")
    return say + [f"CHECK: {b}" for b in dict.fromkeys(f["bad"])]


def changes(now, was):
    """What got harder or easier than the kept run: only what is past the luck of a few tries."""
    say = []
    if now["fights"] and was["fights"]:
        for key, what, least in (("shots", "shots a kill", 1.5), ("lost", "of her life lost fighting", 0.15), ("run_lost", "of her life lost running", 0.15)):
            a, b = was[key], now[key]
            if a is None or b is None or abs(a - b) < least: continue
            show = (lambda v: f"{v:.1f}") if key == "shots" else (lambda v: f"{v:.0%}")
            say.append(f"{'HARDER' if b > a else 'EASIER'}: {show(a)} -> {show(b)} {what}")
    return say


def read(path): return [json.loads(l) for l in open(path)] if Path(path).exists() else []


def report(rows, base, bio2):
    now, was = sums(rows), sums(base)
    show = lambda v, form: "-" if v is None else format(v, form)
    print(f"{'fight':14}{'lvl':>4} {'gun':9}{'won':>5}{'shots':>7}{'RE2':>6}{'secs':>6}{'lost':>6}{'blow':>6}{'RE2':>5} |{'past':>6}{'caught':>8}{'lost':>6}")
    notes = []
    for f in play.fights():
        n = now.get(f["name"])
        if not n: continue
        re2 = re2_shots(bio2, f["enemy"], f["gun"])
        print(f"{f['name']:14}{f['level']:>4} {f['gun']:9}{str(n['won']) + '/' + str(n['fights']):>5}{show(n['shots'], '.1f'):>7}{show(re2, '.1f'):>6}"
              f"{show(n['seconds'], '.0f'):>6}{show(n['lost'], '.0%'):>6}{show(n['blow'], '.0%'):>6}{show(n['re2_blow'], '.0%'):>5} |"
              f"{str(n['past']) + '/' + str(n['runs']):>6}{show(n['caught'], '.1f'):>8}{show(n['run_lost'], '.0%'):>6}")
        notes += [f"  {f['name']}: {s}" for s in flags(n, re2) + (changes(n, was[f["name"]]) if f["name"] in was else [])]
    print("\n" + ("\n".join(notes) if notes else "Nothing stands out."))
    if not bio2: print("(no BALANCE_BIO2: RE2's shots left out)")


def run(names, how, tries, out):
    """Each try is a game of its own: AT_ONCE of them at a time."""
    for n in names: assert n in [f["name"] for f in play.fights()], f"no fight {n} in fights.tsv"
    jobs = [(f["name"], h, t) for t in range(tries) for f in play.fights() if not names or f["name"] in names for h in how]
    seen = set()
    if how == ["learn"]: jobs = [j for j in jobs if (s := next(f["save"] for f in play.fights() if f["name"] == j[0])) not in seen and not seen.add(s)]
    out.unlink(missing_ok=True)
    going, free = {}, list(range(AT_ONCE))
    logs = out.parent / "logs"; logs.mkdir(parents=True, exist_ok=True)
    while jobs or going:
        while jobs and free:
            name, h, t = jobs.pop(0); w = free.pop()
            p = subprocess.Popen([sys.executable, str(HERE / "play.py"), "--out", str(out), "--only", name, "--how", h, "--moment", str(t), "--worker", str(w)],
                                 stdout=open(logs / f"{name}-{h}-{t}.txt", "w"), stderr=subprocess.STDOUT)
            going[p.pid] = (p, w)
        pid, _ = os.wait()
        if pid in going: free.append(going.pop(pid)[1])


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("what", choices=("play", "report", "keep", "learn")); p.add_argument("names", nargs="*")
    p.add_argument("--tries", type=int, default=2); p.add_argument("--how", default="fight,pass")
    p.add_argument("--last", default=os.environ.get("BALANCE_LAST", str(HERE.parents[2] / "build/balance/last.jsonl")))
    p.add_argument("--base", default=str(BASE)); p.add_argument("--bio2", default=os.environ.get("BALANCE_BIO2", ""))
    a = p.parse_args(); last = Path(a.last)
    if a.what == "learn":
        out = last.with_name("learn.jsonl"); run(a.names, ["learn"], 1, out)
        for r in read(out): print(f"{r['name']}: {r['result']} {r.get('why', '')}")
        return
    if a.what == "play": run(a.names, a.how.split(","), a.tries, last)
    rows = read(last)
    if not rows: sys.exit(f"nothing played yet ({last})")
    if a.what == "keep":
        old = [r for r in read(a.base) if r["name"] not in {x["name"] for x in rows}]
        keep = [{k: v for k, v in r.items() if k not in ("wall", "why", "gun_id")} for r in rows]
        Path(a.base).write_text("".join(json.dumps(r) + "\n" for r in old + keep)); print(f"kept {len(rows)} tries"); return
    report(rows, read(a.base), a.bio2)


if __name__ == "__main__": main()
