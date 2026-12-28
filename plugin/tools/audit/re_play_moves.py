#!/usr/bin/env python3
"""The moves (animations) RE2's code plays on each enemy, against the ones ours can ever play on it.

A move RE2 plays that ours never does is likely a behaviour we lack. One ours plays that RE2 never does on that enemy
is likely a wrong clip. Move numbers only, in the game's own banks (own, sub0, sub1; sub1 holds the player's).

    plugin/tools/audit/refresh.sh moves [EM10]          what's missing, enemy by enemy
    plugin/tools/audit/refresh.sh moves --update STORE  re-reads which moves our profiles pick (moves_ours.tsv)
"""
from __future__ import annotations

import re
import subprocess
import sys
from pathlib import Path
from typing import Dict, FrozenSet, List, NamedTuple, Optional, Set, Tuple

from re_play_chunks import Chunk, PLUGIN, blank, chunks, read

HERE = Path(__file__).resolve().parent
OURS_TSV = HERE / "moves_ours.tsv"
RULES = PLUGIN / "runtime" / "pe_re_battle_re2.c"
NO_MOVE = 0xFF
ANY = None                                   # a number only the running game knows
Values = Optional[FrozenSet[int]]
Move = Tuple[str, int]                       # bank, number
TOKENS = re.compile(r"0[xX][0-9a-fA-F]+|\d+|[A-Za-z_]\w*|->|<<|>>|[=!<>]=|&&|\|\||[-+*/%&|^~!?:()\[\].,<>=]")
CASTS = {"SCHAR", "UCHAR", "SHORT", "USHORT", "LONG", "ULONG", "INT", "int", "UINT", "ULONGPTR", "BYTE"}
YES_NO = re.compile(r"\bCdir_ck\b|\bRev_flg\b")
SET = re.compile(r"\bpEm\s*->\s*Move_no\s*(\+\+|\+=|=(?!=))\s*([^;]*);"
                 r"|\bMot_play\w*\s*(\()\s*pEm\s*,\s*([^,;]+),")
BANK = re.compile(r"\bJoint_move(?:2|_p)?\s*\(\s*[^,]+,\s*(?:\(\w+\))?\s*([\w>-]+)")
SHARED = {"EM39": "EM2E"}


def group_of(kind: int) -> str:
    """The RE2 source an enemy's kind runs: every zombie EM10's, the poison ivy the ivy's."""
    return "EM10" if 0x10 <= kind < 0x20 else SHARED.get(f"EM{kind:02X}", f"EM{kind:02X}")


def nested(text: str):
    """A table's body as lists of numbers (an entry that isn't one: None)."""
    out, stack = [], []
    for tok in re.findall(r"[{}]|[^{},]+", text):
        if tok == "{":
            stack.append(out)
            out = []
        elif tok == "}":
            if not stack:
                break
            stack[-1].append(out)
            out = stack.pop()
        elif tok.strip():
            m = re.fullmatch(r"-?(?:0[xX][0-9a-fA-F]+|\d+)", tok.strip())
            out.append(int(tok, 0) if m else None)
    return out[0] if out else []


def flat(v) -> List[Optional[int]]:
    return [n for x in v for n in flat(x)] if isinstance(v, list) else [v]


class Expression:
    """Every value a C expression can have, as far as the source tells."""

    def __init__(self, text: str, tables: Dict[str, list]):
        text = re.sub(r"\(\(\w+\s*\(\*\)\(\)\)\s*(\w+)\)", r"\1", text)      # ((ULONG (*)())Cdir_ck)(..)
        self.t, self.i, self.tables = TOKENS.findall(text), 0, tables

    def peek(self) -> str:
        return self.t[self.i] if self.i < len(self.t) else ""

    def take(self) -> str:
        self.i += 1
        return self.t[self.i - 1] if self.i <= len(self.t) else ""

    LEVELS = [{"||"}, {"&&"}, {"|"}, {"^"}, {"&"}, {"==", "!="}, {"<", ">", "<=", ">="}, {"<<", ">>"}, {"+", "-"}, {"*", "/", "%"}]

    def value(self) -> Values:
        v = self.level(0)
        if self.peek() == "?":
            self.take()
            a = self.value()
            self.take()
            b = self.value()
            return ANY if a is ANY or b is ANY else a | b
        if self.peek() == "=":
            self.take()
            return self.value()
        return v

    def level(self, n: int) -> Values:
        if n == len(self.LEVELS):
            return self.unary()
        v = self.level(n + 1)
        while self.peek() in self.LEVELS[n]:
            v = self.apply(self.take(), v, self.level(n + 1))
        return v

    @staticmethod
    def apply(op: str, a: Values, b: Values) -> Values:
        if op in ("==", "!=", "<", ">", "<=", ">=", "&&", "||"):
            return frozenset((0, 1))
        if a is ANY or b is ANY:
            known = b if a is ANY else a
            if known is ANY:
                return ANY
            if op == "&" and max(known) < 256:
                return frozenset(n for n in range(256) if any(n & k == n for k in known))
            if op == "%" and a is ANY and 0 < max(known) <= 256:
                return frozenset(range(max(known)))
            if (op == "*" and all(k % 256 == 0 for k in known)) or (op == "<<" and a is ANY and min(known) >= 8):
                return frozenset((0,))                     # nothing of it in the low byte, the move's
            return ANY
        do = {"|": int.__or__, "^": int.__xor__, "&": int.__and__, "<<": lambda x, y: x << (y & 31),
              ">>": lambda x, y: x >> (y & 31), "+": int.__add__, "-": int.__sub__, "*": int.__mul__,
              "/": lambda x, y: x // y if y else 0, "%": lambda x, y: x % y if y else 0}[op]
        return frozenset(do(x, y) for x in a for y in b)

    def unary(self) -> Values:
        tok = self.take()
        if tok == "-":
            v = self.unary()
            return ANY if v is ANY else frozenset(-n for n in v)
        if tok == "!":
            self.unary()
            return frozenset((0, 1))
        if tok in ("~", "*", "&"):
            self.unary()
            return ANY
        if tok == "(":
            if self.peek() in CASTS:
                while self.take() not in (")", ""):
                    pass
                return self.unary()
            v = self.value()
            self.take()
            return self.after(v)
        if re.match(r"\d", tok):
            return frozenset((int(tok, 0),))
        return self.name(tok)

    def inside(self, close: str) -> Values:
        v = self.value() if self.peek() != close else ANY
        while self.peek() == ",":
            self.take()
            self.value()
        self.take()
        return v

    def after(self, v: Values) -> Values:
        while self.peek() in ("(", "[", "->", "."):
            tok = self.take()
            if tok == "(":
                self.inside(")")
            elif tok == "[":
                self.inside("]")
            else:
                self.take()
            v = ANY
        return v

    def name(self, tok: str) -> Values:
        if tok in self.tables and self.peek() == "[":
            rows = [self.tables[tok]]
            while self.peek() == "[":
                self.take()
                at = self.inside("]")
                rows = [x for r in rows if isinstance(r, list) for i, x in enumerate(r) if at is ANY or i in at]
            if self.peek() not in (".", "->"):
                found = [n for r in rows for n in flat(r)]
                return frozenset(found) if found and None not in found else ANY
        last = tok
        while self.peek() in ("(", "[", "->", "."):
            t = self.take()
            if t == "(":
                self.inside(")")
            elif t == "[":
                self.inside("]")
            else:
                last = self.take()
        return frozenset((0, 1)) if YES_NO.search(last) else ANY


class Plays(NamedTuple):
    moves: Set[Move]
    unsure: List[str]        # what it plays by a number the source alone doesn't tell


def tables_of(pieces: List[Chunk]) -> Dict[str, list]:
    out = {}
    for c in pieces:
        code = blank(c.text)
        if not c.is_function and "=" in code and "{" in code:
            out[c.name] = nested(code.split("=", 1)[1])
    return out


def local_tables(c: Chunk) -> Dict[str, list]:
    """The tables a routine keeps inside itself."""
    code = blank(c.text)
    return {m.group(1): nested(code[m.end() - 1:]) for m in re.finditer(r"\b([A-Za-z_]\w*)\s*(?:\[\w*\]\s*)+=\s*\{", code)} \
        if c.is_function else {}


def home_bank(text: str) -> str:
    """The bank an enemy's routines are handed as Kan."""
    m = re.search(r"routine_0\s*\[[^\]]*\]\s*\(\s*pEm\s*,\s*pEm->p(Sub0_|Sub1_)?kan", text, re.I)
    return {"sub0_": "sub0", "sub1_": "sub1"}.get((m.group(1) or "").lower(), "own") if m else "own"


def on_enemy(c: Chunk) -> bool:
    """The player's own turns (held, struck, killed) call her pEm as well: her clips, not the enemy's."""
    head = blank(c.text).split("{", 1)[0]
    return "PLAYER_WORK* pEm" not in re.sub(r"\s+\*", "*", head) and not re.search(r"_(?:pl|spl)(?:dm|die|_|\d)", c.name, re.I)


def plays(c: Chunk, tables: Dict[str, list], home: str, kept: Dict[str, Set[int]] = {}, swaps: bool = False) -> Plays:
    code, moves, unsure = blank(c.text), set(), []
    if not c.is_function or not on_enemy(c):
        return Plays(moves, unsure)
    banks = [(m.start(), {"pEm->pKan_t_ptr": "own", "pEm->pSub0_kan_t_ptr": "sub0", "pEm->pSub1_kan_t_ptr": "sub1",
                          "pEm->pRoom_kan_t_ptr": "room"}.get(m.group(1), home)) for m in BANK.finditer(code)]
    last: Set[Move] = set()
    for m in SET.finditer(code):
        bank = next((b for at, b in banks if at > m.start()), banks[-1][1] if banks else home)
        how, what = m.group(1) or m.group(3), (m.group(2) if m.group(1) else m.group(4)) or ""
        if how == "(":                   # Mot_play(pEm, move, ..): plays it with the bank the enemy's routines are handed
            bank = home
        elif how != "=":
            step = 1 if how == "++" else int(what, 0) if re.fullmatch(r"\d+", what.strip()) else 0
            moves |= {(b, n + step) for b, n in last}
            continue
        said = [what]
        for name, values in kept.items():
            said = [s.replace(name, str(n)) for s in said for n in (sorted(values) if name in s else [0])]
        every = [Expression(s, tables).value() for s in said]
        v = ANY if ANY in every else frozenset().union(*every)
        if v is ANY:
            unsure.append(" ".join(what.split()))
            continue
        last = {(bank, n & 0xFF) for n in v}
        moves |= last
    turn = {"own": "sub0", "sub0": "own"} if swaps else {}
    return Plays({(turn.get(b, b), n) for b, n in moves if b != "room" and n != NO_MOVE}, unsure)


def source(bio2: Path, group: str) -> Dict[str, List[Chunk]]:
    return {p.name: chunks(read(p)) for p in sorted(bio2.glob(f"{group}*.C"))}


def re2_moves(bio2: Path, group: str) -> Dict[str, Tuple[str, Plays]]:
    """Every routine of the enemy that plays a move: its file and what it plays."""
    files = source(bio2, group)
    home = home_bank("".join(blank(c.text) for cs in files.values() for c in cs))
    tables = tables_of([c for cs in files.values() for c in cs])
    text = "".join(blank(c.text) for cs in files.values() for c in cs)
    swaps = "pSub0_kan_t_ptr = pEm->pKan_t_ptr" in text       # Em2a_Init: its own bank and sub0 change places
    # what the enemy keeps for itself and plays by (its gait: Em10_Init's FREE_UB(0))
    extra: Dict[str, Set[int]] = {}
    for c in [c for cs in files.values() for c in cs if c.is_function]:
        for m in re.finditer(r"\b(FREE_UB\(0\))\s*=(?!=)\s*([^;]*);", blank(c.text)):
            v = Expression(m.group(2), {**tables, **local_tables(c)}).value()
            if v is not ANY:
                extra.setdefault(m.group(1), set()).update(v)
    out = {}
    for name, cs in files.items():
        own = {**tables, **tables_of(cs)}
        for c in cs:
            p = plays(c, {**own, **local_tables(c)}, home, extra, swaps)
            if p.moves or p.unsure:
                out[c.name] = (name, p)
    return out


def rule_clips(text: str) -> Dict[int, Set[Move]]:
    """The clips battle_clips adds to each kind's pack (pe_re_battle_re2.c), by kind."""
    code = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
    then = {m.group(1): {int(n, 0) for n in re.findall(r"\w+", m.group(2))}
            for m in re.finditer(r"uint8_t\s+(\w+)\[\]\s*=\s*\{([^}]*)\}", code)}
    lists: Dict[str, Set[Move]] = {}
    for m in re.finditer(r"PeReBattleClip\s+(\w+)\[\]\s*=\s*\{(.*?)\};", code, re.S):
        got: Set[Move] = set()
        for row in re.finditer(r'\{"\w+",\s*(\w+)(?:,\s*(NULL|"\w+"))?(?:,\s*(\w+))?', m.group(2)):
            bank = "own" if row.group(2) in (None, "NULL") else row.group(2).strip('"')
            got |= {(bank, n) for n in {int(row.group(1), 0)} | then.get(row.group(3) or "", set())}
        lists[m.group(1)] = got
    out: Dict[int, Set[Move]] = {}
    for m in re.finditer(r"case (0x[0-9A-Fa-f]+): return CLIPS\((\w+)\)", code):
        out[int(m.group(1), 16)] = lists.get(m.group(2), set())
    zombie = re.search(r"kind < 0x20\) return CLIPS\((\w+)\)", code)
    if zombie:
        out.update({k: lists.get(zombie.group(1), set()) for k in range(0x10, 0x20)})
    return out


def scene_moves(text: str) -> Set[Move]:
    """Room scenes select their own moves, independently of the battle pack."""
    code = blank(text)
    tables = {m.group(1): nested(code[m.end() - 1:]) for m in re.finditer(r"\b(\w+)\[\]\s*=\s*\{", code)}
    got = set()
    for m in re.finditer(r"\bout\.move\s*=\s*([^;]+);", code):
        choices = Expression(m.group(1), tables).value()
        if choices is not ANY:
            got.update(("own", n) for n in choices)
    return got


class Role(NamedTuple):
    kind: int
    role: str
    move: Move


def our_roles(path: Path = OURS_TSV) -> List[Role]:
    rows = [line.split("\t") for line in path.read_text(encoding="utf-8").splitlines() if line and line[0] != "#"]
    return [Role(int(k, 16), role, (bank, int(n))) for k, role, bank, n in rows]


def update(store: str, program: Path) -> int:
    got = subprocess.run([str(program), "--audit-moves", store, "re2"], capture_output=True, text=True)
    if got.returncode:
        print(got.stderr, file=sys.stderr)
        return 1
    rows = {(m.group(1).upper(), role, bank, int(n)) for asset, role, bank, n in
            (line.split("\t") for line in got.stdout.splitlines()) for m in [re.search(r"/em([0-9a-f]{2})", asset)] if m}
    OURS_TSV.write_text("# The RE2 move each role of our enemies' profiles plays: kind, role, bank, number (re_play_moves.py --update).\n"
                        + "".join(f"{k}\t{r}\t{b}\t{n}\n" for k, r, b, n in sorted(rows)), encoding="utf-8")
    print(f"{OURS_TSV.name}: {len(rows)} rows")
    return 0


class Report(NamedTuple):
    group: str
    missing: Dict[Move, List[str]]      # a move of RE2's ours never plays -> the routines that play it
    strange: Dict[Move, List[str]]      # a move of ours RE2 never plays on it -> our clips
    unsure: List[Tuple[str, str]]       # routine, expression


def report(bio2: Path, group: str, roles: List[Role], clips: Dict[int, Set[Move]]) -> Report:
    theirs: Dict[Move, List[str]] = {}
    unsure = []
    for name, (_, p) in re2_moves(bio2, group).items():
        for m in p.moves:
            theirs.setdefault(m, []).append(name)
        unsure += [(name, e) for e in p.unsure]
    ours: Dict[Move, List[str]] = {}
    for r in roles:
        if group_of(r.kind) == group:
            ours.setdefault(r.move, [])
            if r.role not in ours[r.move]:
                ours[r.move].append(r.role)
    for kind, moves in clips.items():
        if group_of(kind) == group:
            for m in moves:
                ours.setdefault(m, [])
    missing = {m: sorted(set(theirs[m])) for m in sorted(theirs) if m not in ours}
    return Report(group, missing, {m: ours[m] for m in sorted(ours) if m not in theirs}, unsure)


def groups(bio2: Path) -> List[str]:
    return sorted({m.group(1) for p in bio2.glob("EM*.C") for m in [re.match(r"(EM[1-3][0-9A-F])", p.name)] if m})


def reports(bio2: Path) -> List[Report]:
    roles, clips = our_roles(), rule_clips(read(RULES))
    young = PLUGIN / "enemy" / "pe_enemy_young_scene_re2.c"
    if young.exists():
        clips.setdefault(0x27, set()).update(scene_moves(read(young)))
    fought = {group_of(r.kind) for r in roles}
    return [report(bio2, g, roles, clips) for g in groups(bio2) if g in fought]


def show(r: Report) -> List[str]:
    out = [f"{r.group}: {len(r.missing)} moves ours never plays, {len(r.strange)} ours plays that its code never does"]
    out += [f"  missing  {b}:{n:<3} {', '.join(who)}" for (b, n), who in r.missing.items()]
    out += [f"  ours only {b}:{n:<3} {', '.join(who) or 'a clip of battle_clips'}"
            + ("  <- the PLAYER's bank" if b == "sub1" else "") for (b, n), who in r.strange.items()]
    out += [f"  can't tell {name}: {e}" for name, e in r.unsure]
    return out


def main() -> int:
    bio2, args = Path(sys.argv[1]), sys.argv[2:]
    if args and args[0] == "--update":
        return update(args[1], PLUGIN.parent / "build" / "plugin" / "tests" / "pe-re-enemy-audit")
    want = args[0].upper() if args else ""
    found = [r for r in reports(bio2) if not want or r.group == want]
    for r in found:
        print("\n".join(show(r)))
    print(f"{sum(len(r.missing) for r in found)} moves missing over {len(found)} enemies")
    return 0


if __name__ == "__main__":
    sys.exit(main())
