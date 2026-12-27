#!/usr/bin/env python3
"""Plays the fights of fights.tsv in the game with a simple bot and writes what each cost: one JSON line a try.

    play.py --out FILE [--only NAME,NAME] [--how fight,pass] [--moment N] [--worker ID] [--pictures DIR]

The bot is the same every time, so runs compare; it is no measure of a player's skill. It shoots the nearest enemy when
the gauge is full, backs off from one that is close until then, and shakes off a hold. With "pass" it doesn't shoot: it
runs to where fights.tsv says, wide of the enemies. Where the game, the saves and the harness are: see README.md.
"""
import argparse, fcntl, functools, heapq, json, math, os, re, shutil, struct, sys, time
from pathlib import Path

HERE = Path(__file__).resolve().parent
FIELDS = ("name", "save", "at", "camera", "level", "gun", "enemy", "joins", "to", "what")
# the PE gun each is on and its own Attack: RE2's plain and custom guns share one (pe_re_gear_re2.c)
PE_GUN = {"starter": ("44", None), "handgun": ("45", 40), "shotgun": ("68", 48), "magnum": ("7C", 85)}
FIGHT_SECONDS, PASS_SECONDS, FULL = 90, 40, 9000
KINDS = ("Street", "Police station", "Other")
PADS = [("right",), ("right", "up"), ("up",), ("up", "left"), ("left",), ("left", "down"), ("down",), ("down", "right")]
CELL = 500
MENU = "Play imported games/"


def env(name):
    if name not in os.environ: sys.exit(f"{name} isn't set: see {HERE / 'README.md'}")
    return Path(os.environ[name])


def fights():
    rows = [l.rstrip("\n").split("\t") for l in open(HERE / "fights.tsv") if l.strip() and l[0] != "#"]
    return [dict(zip(FIELDS, r)) for r in rows]


def known():
    """The walls met in each room (--how learn): save -> cells of CELL units."""
    p = HERE / "walls.tsv"
    if not p.exists(): return {}
    return {r[0]: {tuple(map(int, q.split(","))) for q in r[1].split()} for r in (l.rstrip("\n").split("\t") for l in open(p)) if len(r) == 2}


def keep(save, walls):
    with open(HERE / "walls.tsv", "a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        all_ = known(); all_[save] = walls
        (HERE / "walls.tsv").write_text("".join(f"{n}\t{' '.join(f'{x},{z}' for x, z in sorted(w))}\n" for n, w in sorted(all_.items())))


def cell(p): return round(p[0] / CELL), round(p[1] / CELL)


def way(a, b, walls, foes=()):
    """The shortest way from cell a to b over what isn't known to be wall, wide of the enemies."""
    danger = {}
    for f in foes:
        c = cell(f)
        for dx in range(-3, 4):
            for dz in range(-3, 4):
                d = math.hypot(dx, dz)
                if d <= 3: danger[c[0] + dx, c[1] + dz] = danger.get((c[0] + dx, c[1] + dz), 0) + 12 / (1 + d)
    seen, line = {a: (0, None)}, [(0, a)]
    while line:
        far, c = heapq.heappop(line)
        if c == b:
            out = []
            while c is not None: out.append(c); c = seen[c][1]
            return out[::-1]
        if far > seen[c][0]: continue
        for dx in (-1, 0, 1):
            for dz in (-1, 0, 1):
                n = (c[0] + dx, c[1] + dz)
                if n == c or n in walls or (dx and dz and ((n[0], c[1]) in walls or (c[0], n[1]) in walls)): continue
                if max(abs(n[0] - a[0]), abs(n[1] - a[1])) > 90: continue
                d = far + math.hypot(dx, dz) + danger.get(n, 0)
                if n in seen and seen[n][0] <= d: continue
                seen[n] = (d, c); heapq.heappush(line, (d, n))
    return None


def turned(a, b):
    """From b to a, the short way round."""
    return (a - b + math.pi) % (2 * math.pi) - math.pi


def boot(worker):
    """The game with a card's first save loaded, in a run folder of its own."""
    sys.path.insert(0, str(env("BALANCE_HARNESS")))
    from pedebug.game import Session
    from pedebug import flows
    game, card, runs = env("BALANCE_GAME"), env("BALANCE_CARD"), env("BALANCE_RUNS")
    user = game / "userdata"
    name, companion = (card / "names").read_text().split("\n")[:2]
    mine = runs / f"card-{worker}"
    mine.mkdir(parents=True, exist_ok=True)
    shutil.copy(card / "block.bin", mine / Path(name).name)
    files = {str(p.relative_to(user)): p.read_bytes() for p in user.rglob("*") if p.is_file() and p.name != "pe_mods.ini"}
    files["bu00/.pe-ext/" + companion] = (card / "companion.pex").read_bytes()
    places = runs / f"places-{worker}"
    os.environ["PE_TEST_RE_PLACES"] = str(places)
    s = Session(game / "parasite-eve-pc", runs / f"run-{worker}", cards=[mine / Path(name).name],
                mods_ini=(user / "pe_mods.ini").read_text(), disc1=str(env("BALANCE_DISC1")), disc2=str(env("BALANCE_DISC2")),
                extra_files=files)
    flows.load_save(s, flows.slot_of(mine / Path(name).name))
    s.advance(120)
    s.pad, s.places = 0, places
    s.command = functools.partial(command, s)
    return s


def command(s, line, timeout=1200):
    """The harness's own, a frame at a time and with the pad still held: Aya doesn't stop to be asked."""
    out, verb = s.ctl / "out", line.split()[0]
    seen = len(out.read_text().splitlines()) if out.exists() else 0
    tmp = s.ctl / "cmd.tmp"; tmp.write_text(line + "\n"); tmp.replace(s.ctl / "cmd")
    for _ in range(timeout):
        s.advance(1, s.pad)
        for answer in out.read_text().splitlines()[seen:] if out.exists() else []:
            if answer.startswith("ok " + verb): return answer
            if answer.startswith("err " + verb): raise RuntimeError(f"{line}: {answer}")
    raise RuntimeError(f"no answer to {line}")


class Bot:
    def __init__(self, s, pictures):
        import pedebug.game as g
        self.s, self.buttons, self.pictures, self.turn, self.turns, self.camera, self.fought, self.sideways = s, g.BUTTONS, pictures, 0.0, {}, -1, None, math.pi / 2

    def rows(self): return {r["label"]: r["value"] for r in self.s.mod_state("pe_re_play")["rows"]}
    def set(self, name, value): self.s.command(f"ini-set {MENU}{name} {value}")
    def log(self, since): return [l.split(": ", 1)[-1] for l in self.s.mods_log()[since:]]

    def scale(self): return float(re.search(r"scale ([\d.]+)\.", self.rows()["Status"]).group(1))

    @staticmethod
    def hold(lines, held, now):
        """When she was last taken hold of, or None."""
        for l in lines:
            if "holds Aya" in l: held = now
            if re.search("is off Aya|thrown off|goes down|kicks|stamps", l): held = None
        return held

    def picture(self, name):
        if self.pictures:
            p = self.s.shot(name)
            shutil.copy(p, Path(self.pictures) / f"{name}.png")

    def enter(self, fight, how):
        """Into the fight's room, with its level and gun."""
        s, folder = self.s, env("BALANCE_SAVES")
        d = bytearray(Path(str(folder) + fight["save"] + ".resave").read_bytes())
        if fight["at"] != "-": struct.pack_into("<ii", d, 8, *map(int, fight["at"].split(",")))
        if fight["camera"] != "-": d[5] = int(fight["camera"])
        for p in s.dir.rglob("re_play_checkpoint.bin"): p.write_bytes(bytes(d))
        for kind in KINDS: self.set(f"Battles/{kind} battles", 0)      # (none until she is armed)
        self.set("Battles/Fights start", 2)
        self.s.command("ini-set PE Enhancements/Combat/Parasite Energy/Half-bar turns " + ("1" if how == "fight" else "0"))   # (half a bar has no Escape)
        self.set("Controls & UI/Tank controls", 0)
        self.set("Battles/R1 starts a fight", 1 if how == "fight" else 0)
        self.set("Battles/Who joins a fight you start", 1 if fight["joins"] == "one" else 0)
        s.command(f"mod-action {MENU}Title menu"); s.advance(60)
        for _ in range(5): s.press("right", hold=4, after=10)
        s.press("cross"); s.advance(60)
        want = fight["save"].split("/")[1]
        if f"Room {want}" not in self.rows()["Status"]: raise RuntimeError(f"not in {want}: {self.rows()['Status']}")
        self.arm(fight["gun"])
        s.command(f"set-stat level {fight['level']}"); s.command(f"set-stat hp-rank {fight['level']}")
        s.advance(4)
        for kind in KINDS: self.set(f"Battles/{kind} battles", 0 if how == "learn" else 1)

    def arm(self, gun):
        """Her own starting pistol, or the game's gun by its number: one of those the cheat gives."""
        s = self.s
        s.command(f"mod-action {MENU}Testing/Give all weapons"); s.advance(5)
        if gun == "starter": s.command("give " + PE_GUN["starter"][0])
        bag = [int(v, 16) for v in s.command("bag").split()[-1].split(",")]
        want = PE_GUN[gun]
        for i, v in enumerate(bag):
            if not 0x100 <= v < 0x180: continue
            try: got = s.command(f"equip {i}")
            except Exception: continue
            if got.split("id=")[-1].split()[0] == want[0] and want[1] in (None, s.battle()["weapon"]["base"][0]): return
        raise RuntimeError(f"no {gun} in the bag")

    # ---- moving: the pad is the camera's, so which way it takes her is learnt from how she went ----
    def go(self, state, angle, frames=6):
        """Runs along `angle` (radians in the field) for some frames."""
        want = (angle - self.turn) % (2 * math.pi)
        k = round(want / (math.pi / 4)) % 8
        a, self.s.pad = self.place(state), 0
        after = self.s.advance(frames, sum(self.buttons[b] for b in PADS[k]))
        b = self.place(after)
        if math.hypot(b[0] - a[0], b[1] - a[1]) > frames * 0.5:
            went = math.atan2(b[1] - a[1], b[0] - a[0])
            off = turned(went - k * math.pi / 4, self.turn)
            if abs(off) > math.pi / 5: self.turn += off      # (another camera; a wall's slide is less)
        return after

    @staticmethod
    def place(state):
        p = state.player["position"]
        return p[0] / 65536, p[2] / 65536

    def nearest(self, battle, at):
        live = [e for e in battle["enemies"] if e["hp"] > 0]
        far = lambda e: math.hypot(e["position"][0] / 65536 - at[0], e["position"][2] / 65536 - at[1])
        if not live: return None, 0, 0
        e = min(live, key=far)
        return e, far(e), math.atan2(e["position"][2] / 65536 - at[1], e["position"][0] / 65536 - at[0])

    # ---- one try ----
    def fight(self, fight, tag):
        s = self.s
        for reach in (4500, 3000, 2000, 1200):
            came = self.passes(fight, tag, until=reach)
            if came["result"] != "there": return {**came, "result": "never met: " + came["result"]}
            s.pad = 0; state = s.advance(2); per, begun = self.scale(), state.vblanks
            for _ in range(3):
                if s.battle()["active"]: break
                s.press("r1", 3, 10); state = s.advance(20)
            b = s.battle()
            if b["active"]: break
        self.turn = 0.0
        if not b["active"]: return {"result": "no fight"}
        while b["player"]["atb"] < FULL and s.state.vblanks - state.vblanks < 600: s.advance(4); b = s.battle()
        start = s.state.vblanks
        out = {"hp_max": b["player"]["max_hp"], "attack": b["weapon"]["base"][0] + b["weapon"]["bonus"][0], "gun_id": b["weapon"]["id"]}
        hp0 = hp = b["player"]["hp"]; foes = {}; blows = []; volleys = 0; tried = 0; queued = -1; over = None; mains = spent = top = 0; landed = []; shot0, hit0 = self.told("fired"), self.told("hit"); kills = []
        held = None; seen = len(s.mods_log()); died = False
        while True:
            state = s.state; b = s.battle(); now = (state.vblanks - start) / 60
            lines = self.log(seen); seen += len(lines); held = self.hold(lines, held, now)
            for l in lines:
                m = re.search(r"lands move \d+ \((\d+) of 200\)", l)
                if m: landed.append(int(m.group(1)) / 200)
            if not b["active"]: break
            if b["player"]["hp"] < hp and held is not None: held = now
            if b["player"]["hp"] < hp: blows.append(round((hp - b["player"]["hp"]) / b["player"]["max_hp"], 3))
            hp = b["player"]["hp"]
            for e in b["enemies"]:
                f = foes.setdefault(e["actor"], {"max": e["max_hp"], "hp": e["max_hp"], "from": now})
                top = max(top, e["max_hp"])       # (a spider's young aren't what RE2's number is for)
                if e["hp"] != f["hp"]: print(f"  {now:5.1f} foe {e['actor']} life {f['hp']} -> {e['hp']}, {self.told('fired') - shot0} fired, {self.told('hit') - hit0} hit")
                if e["hp"] <= 1 < f["hp"] and f["max"] == top: mains += 1; spent = self.told("fired") - shot0      # (1: down, and dying)
                if e["hp"] <= 0 < f["hp"]:
                    kills.append(round(now - f["from"], 1))
                if e["hp"] > f["hp"]: f["from"], f["max"] = now, e["max_hp"]     # (another in its place)
                f["hp"] = e["hp"]
            if hp <= 0: died = True; break
            if now > FIGHT_SECONDS: break
            at = self.place(state); e, far, way = self.nearest(b, at)
            if b["frame"] % 90 < 6: self.picture(f"{tag}-{int(now):02d}")
            if held is not None and now - held < 4: s.press("cross", 2, 1); s.press("circle", 2, 1); continue
            if e is None:                                        # all down: over, unless another is on its way
                over = over or now
                if now - over > 4: break
                s.press("cross", 3, 6); continue
            over = None
            if (b["queue_count"] and b["mode"] != 1): s.advance(6); continue
            if b["mode"] == 1:                                   # the dome is up: a press a round, till she fires
                if b["queue_count"] == queued: tried += 1
                queued = b["queue_count"]
                if tried < 3: s.press("cross", 3, 4)
                else:                                            # out of reach, or lying where no shot goes
                    for _ in range(4):
                        if s.battle()["mode"] == 1: s.press("circle", 3, 4)
                    tried, queued = 0, -1
                    if far * per > 2500: self.go(s.state, way, 30)
                    else: self.go(s.state, way + math.pi, 20)
                if s.battle()["mode"] != 1 and tried < 3 and queued >= 0: volleys += 1
                continue
            tried, queued = 0, -1
            print(f"  {now:5.1f} hp {hp} gauge {b['player']['atb']} nearest {far * per:.0f} life {e['hp']}")
            if b["player"]["atb"] >= FULL: s.press("cross", 3, 4)
            elif far * per < 2200: self.go(state, way + math.pi)
            else: s.advance(6)
        s.advance(30)
        last = s.battle()
        out.update(result="died" if died else "won" if over or not last["active"] else "timeout", seconds=round(over or now, 1), lost=round((hp0 - max(hp, 0)) / out["hp_max"], 3),
                   blows=blows, landed=landed, foes=len(foes), life=[f["max"] for f in foes.values()], killed=len(kills), mains=mains, shots=spent, hit=self.told("hit") - hit0, volleys=volleys,
                   kill_seconds=kills, bullets=self.told("fired") - shot0)
        return out

    def places(self):
        """The camera, Aya's place and the enemies', as of the last tick (PE_TEST_RE_PLACES)."""
        with open(self.s.places, "rb") as f:
            f.seek(0, 2); f.seek(max(0, f.tell() - 600))
            lines = f.read().decode().split("\n")
        w = next(l for l in lines[-2:0:-1] if l[:1] in "-0123456789" and l).split()
        return int(w[0]), (int(w[1]), int(w[2])), [tuple(map(int, e.split(",")))[1:] for e in w[3:]]

    def room_place(self): return self.spot()[1]
    def foes(self): return self.spot()[2]

    def told(self, what):
        """How many rounds the game has said were "fired", or "hit" somebody, since it began."""
        with open(self.s.places) as f: return sum(l == what + "\n" for l in f)

    def spot(self):
        """places(), carried on through a fight: the room stands still then, and the fight's field is the room's, smaller."""
        if self.fought is None: return self.places()
        (rx, rz), (px, pz), per, foes = self.fought; x, z = self.place(self.s.state)
        there = lambda x, z: (round(rx + (x - px) * per), round(rz + (z - pz) * per))
        return -2, there(x, z), [there(*f) for f in foes]

    def in_fight(self, on):
        """Notes where the fight's field lies in the room as one begins, and forgets it once it is over."""
        if not on: self.fought = None; return
        b = self.s.battle(); foes = [(e["position"][0] / 65536, e["position"][2] / 65536) for e in b["enemies"] if e["hp"] > 0]
        if self.fought is None: self.fought = (self.places()[1], self.place(self.s.state), self.scale(), foes)
        else: self.fought = self.fought[:3] + (foes,)

    # ---- in the room: RE2's own units, the ones the enemies and the walls are in ----
    def step(self, angle, frames=4):
        """Runs along `angle` for some frames; how far she got."""
        camera = self.spot()[0]
        if camera != self.camera: self.s.pad = 0; self.s.advance(2); self.camera = camera     # (a held pad keeps the old view's way)
        self.turn = self.turns.setdefault(camera, self.turn)
        k = round(((angle - self.turn) % (2 * math.pi)) / (math.pi / 4)) % 8
        pad = sum(self.buttons[b] for b in PADS[k])
        if pad != self.s.pad: self.s.pad = pad; self.s.advance(4, pad)                       # (till she goes the new way)
        _, a, _ = self.spot(); began = self.s.state.vblanks
        self.s.advance(frames, self.s.pad)
        now, b, _ = self.spot(); went = math.dist(a, b); frames = max(self.s.state.vblanks - began, 1)
        if went > 106 * frames and now == camera:                                   # (112 a frame at a run; less is along a wall)
            off = turned(math.atan2(b[1] - a[1], b[0] - a[0]) - k * math.pi / 4, self.turn)
            if abs(off) > math.pi / 5: self.turn += off; self.turns[camera] = self.turn
        return went / (112 * frames)

    def head(self, goal, walls, bumps, foes=()):
        """One step of the way to `goal`; a cell she can't get into twice is a wall from then on."""
        me = self.room_place(); path = way(cell(me), cell(goal), walls, foes)
        if not path: walls.clear(); bumps.clear(); return 0      # (somebody in the way was taken for a wall)
        to = path[min(2, len(path) - 1)]
        aim = goal if len(path) < 3 else (to[0] * CELL, to[1] * CELL)
        angle = math.atan2(aim[1] - me[1], aim[0] - me[0])
        self.step(angle); now = self.room_place()                # (nearer by how much of a clear run: a wall's slide isn't)
        got = (math.dist(me, aim) - math.dist(now, aim)) / min(max(math.dist(me, now), 450), 900)
        if got < 0.35 and math.dist(me, aim) > 450:
            n = path[1] if len(path) > 1 else None
            if n and min((math.dist(f, me) for f in self.foes()), default=9999) > 1200:
                bumps[n] = bumps.get(n, 0) + 1
                if bumps[n] > 1: walls.add(n)
            self.sideways = -self.sideways; self.step(angle + self.sideways, 3)
        return got

    def learnt(self, fight, tag):
        """To the goal with no fights on, as a stranger would, noting the walls she meets."""
        goal, start = tuple(map(int, fight["to"].split(","))), self.room_place()
        walls, bumps = set(known().get(fight["save"], ())), {}; began = self.s.state.vblanks; legs = [0]; there = False; to = goal
        while (self.s.state.vblanks - began) / 60 < 170 and len(legs) < 5:        # there and back, twice
            self.head(to, walls, bumps)
            if math.dist(self.room_place(), to) < 900:
                there = True; legs.append(round((self.s.state.vblanks - began) / 60, 1)); to = start if to == goal else goal
        self.picture(tag)
        if there: keep(fight["save"], walls)
        return {"result": "there" if there else "no way", "at": self.room_place(), "walls": len(walls), "foes": self.foes(),
                "legs": legs}

    def passes(self, fight, tag, until=0):
        """To the goal, wide of whoever is on the way; with `until`, only till an enemy is that close."""
        s, walls, bumps = self.s, set(known().get(fight["save"], ())), {}
        if fight["save"] not in known(): return {"result": "no way learnt"}
        goal = tuple(map(int, fight["to"].split(",")))
        state = s.state; start = state.vblanks; hp0 = state.raw["combat"]["player_hp"]; top = state.raw["combat"]["player_max_hp"]
        caught, escapes, was, seen, held, hp, shown, closest, there = 0, 0, False, 0, None, hp0, -9, 99999, False
        while True:
            state = s.state; now = (state.vblanks - start) / 60; hp = state.raw["combat"]["player_hp"]
            fighting = state.raw["combat"]["live_enemies"] > 0
            if fighting and until: s.pad = 0; return {"result": "there", "near": 0}
            if fighting and not was: caught += 1; seen = len(s.mods_log()); held = None; self.turns.pop(-2, None)
            if was and not fighting: s.pad = 0; s.advance(30)
            self.in_fight(fighting); was = fighting
            if now - shown > 2: self.picture(f"{tag}-{int(now):02d}"); shown = now
            if hp <= 0 or now > PASS_SECONDS: break
            if fighting:                                         # caught: shake it off, and on to the way out
                lines = self.log(seen); seen += len(lines); held = self.hold(lines, held, now)
                if held is not None and now - held < 4: s.pad = 0; s.press("cross", 2, 1); s.press("circle", 2, 1); continue
                b = s.battle()
                if b["player"]["atb"] >= FULL and b["mode"] == 0:           # PE's own way out: the menu's Escape, which can fail
                    s.pad = 0; escapes += 1
                    s.press("triangle", 4, 20); s.press("up", 4, 12); s.press("cross", 4, 30)
                    if s.battle()["mode"] != 0: s.press("circle", 4, 10); s.press("circle", 4, 10)
                    continue
            me, foes = self.room_place(), self.foes()
            near = min((math.dist(f, me) for f in foes), default=99999); closest = min(closest, near)
            if until and near < until: return {"result": "there", "near": round(near)}
            if math.dist(me, goal) < 900: there = True; break
            got = self.head(goal, walls, bumps, () if until else foes)
            print(f"  {now:5.1f} at {me} nearest {near:.0f} got {got:.2f} turn {self.turn:.2f} walls {len(walls)}")
        return {"result": "died" if hp <= 0 else "past" if there else "not past", "seconds": round(now, 1), "closest": round(closest),
                "lost": round((hp0 - max(hp, 0)) / top, 3), "caught": caught, "escapes": escapes, "hp_max": top}


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--out", required=True); p.add_argument("--only", default=""); p.add_argument("--how", default="fight,pass")
    p.add_argument("--moment", type=int, default=0); p.add_argument("--worker", default="0"); p.add_argument("--pictures", default="")
    a = p.parse_args()
    s = None
    for f in fights():
        if a.only and f["name"] not in a.only.split(","): continue
        for how in a.how.split(","):
            for n in (a.moment,):
                began = time.time(); r = None
                try:
                    if s is None: s = boot(a.worker)
                    bot = Bot(s, a.pictures); bot.enter(f, how)
                    s.advance(1 + 17 * n)                          # another moment, another roll of the dice
                    tag = f"{f['name']}-{how}{n}"
                    r = {"fight": bot.fight, "pass": bot.passes, "learn": bot.learnt}[how](f, tag)
                except Exception as ex: r = {"result": "error", "why": str(ex)[:300]}
                r = {"name": f["name"], "how": how, "try": n, "level": int(f["level"]), "gun": f["gun"], **r, "wall": round(time.time() - began)}
                with open(a.out, "a") as o: o.write(json.dumps(r) + "\n")
                try: print(*("  # " + l for l in bot.log(0) if l.startswith("battle: ")), sep="\n")    # what the enemies did, by the game's own log
                except Exception: pass
                if s: s.quit(); s = None                           # (a new game each: nothing carries over)


if __name__ == "__main__": main()
