#!/usr/bin/env python3
"""Whether RE2 can ever do what ours never does: follows each enemy's own code from every way it starts.

An enemy's state is two numbers, Routine_0 and Routine_1, and its code writes them out plainly. From the kinds and types
the rooms place, the hits it can take, the enemies it calls in and the room scripts that set its state, this walks the
code a state runs, on to every state that sets, skipping what its kind, type and state rule out. Each behaviour
`refresh.sh sort` lists with a move ours never plays is then:

  play      its placement, a hit or its own choices lead there
  script    only from a state a room's script gives it (a scene, or an ambush the room sets off)
  unplaced  its code can, but only from a placement no room has
  unsure    only if a number the source doesn't tell happens to fit
  never     nothing leads there

    plugin/tools/audit/refresh.sh reach [EM10] [--all] [--disc X.bin ...]

It says what the code allows, not how often: distances, chances and flags count as going either way, so "play" can still
be rare, and "never" is the strong word. --all lists every open behaviour. The rooms are read off the player's discs
and stay with them.
"""
from __future__ import annotations

import argparse
import functools
import multiprocessing
import os
import re
import struct
import sys
from collections import defaultdict
from pathlib import Path
from typing import Dict, FrozenSet, Iterable, List, NamedTuple, Optional, Set, Tuple

import re_play_moves as moves
import re_play_rdt_audit as rdt
import re_play_sort as sort
from re_play_chunks import PLUGIN, TOKEN, _PREPROCESSOR, blank

ANY = moves.ANY
WEAPONS = tuple(range(1, 19))                    # PL_WEP.C, PL_WEP2.C: the hit's Routine_1
PLAY, SCRIPT, UNPLACED, UNSURE, NEVER = "play", "script", "unplaced", "unsure", "never"
TIERS = (PLAY, SCRIPT, UNPLACED, UNSURE)
PLAYER = re.compile(r"\b(?:Player|pPl|pTg|pTarget|pSpl)\b")
MATE = re.compile(r"\bp(?:T|At)$")                                          # another of its own sort
PLAYERS_TURN = re.compile(r"PLDAMEGE|PLDAMAGE|PLDIE|_pl(?:dm|die)|^pl(?:dm|die|dmg|damage)|Pl(?:damage|die)_", re.I)


class State(NamedTuple):
    kind: Optional[int]
    type: Optional[int]
    r0: Optional[int]
    r1: Optional[int]


class Seed(NamedTuple):
    state: State
    why: str


# ---- a routine's statements ----
class Block:
    def __init__(self, code: str):
        self.s, self.i = code, 0
        self.jumps = bool(re.search(r"\bgoto\b", code))

    def space(self) -> None:
        while self.i < len(self.s) and self.s[self.i].isspace():
            self.i += 1

    def word(self, w: str) -> bool:
        self.space()
        if re.match(w + r"\b", self.s[self.i:self.i + len(w) + 1]):
            self.i += len(w)
            return True
        return False

    def paren(self) -> str:
        self.space()
        at, depth = self.i, 0
        while self.i < len(self.s):
            depth += {"(": 1, ")": -1}.get(self.s[self.i], 0)
            self.i += 1
            if not depth:
                break
        return self.s[at + 1:self.i - 1]

    def plain(self) -> tuple:
        at, depth = self.i, 0
        while self.i < len(self.s):
            ch = self.s[self.i]
            depth += {"(": 1, ")": -1, "{": 1, "}": -1, "[": 1, "]": -1}.get(ch, 0)
            if depth < 0:
                break
            self.i += 1
            if ch == ";" and not depth:
                break
        return ("do", self.s[at:self.i].strip(), at)

    def statement(self) -> Optional[tuple]:
        self.space()
        if self.i >= len(self.s) or self.s[self.i] == "}":
            return None
        if self.s[self.i] == "{":
            self.i += 1
            return ("block", self.many())
        if self.s[self.i] == ";":
            self.i += 1
            return ("block", [])
        label = re.compile(r"(case\b[^:;{}]*|default\s*|[A-Za-z_]\w*\s*):(?!:)").match(self.s, self.i)
        if label:
            self.i = label.end()
            said = label.group(1).strip()
            return ("case", said[4:].strip()) if said.startswith("case") else ("case", None) if said == "default" else ("block", [])
        if self.word("if"):
            cond, at = self.paren(), self.i
            yes = self.statement() or ("block", [])
            no = (self.statement() or ("block", [])) if self.word("else") else ("block", [])
            return ("if", cond, yes, no, at)
        if self.word("switch"):
            return ("switch", self.paren(), self.statement() or ("block", []))
        if self.word("while"):
            return ("loop", self.paren(), self.statement() or ("block", []))
        if self.word("for"):
            return ("loop", self.paren(), self.statement() or ("block", []))
        if self.word("do"):
            body = self.statement() or ("block", [])
            return ("loop", self.paren() if self.word("while") else "", body)
        for w in ("break", "return", "continue", "goto"):
            if self.word(w):
                return (w, self.plain()[1])
        return self.plain()

    def many(self) -> List[tuple]:
        out = []
        while True:
            s = self.statement()
            if s is None:
                self.i += 1                      # the closing brace
                return out
            out.append(s)


@functools.lru_cache(maxsize=None)
def words(text: str) -> Tuple[str, ...]:
    return tuple(w for t in dict.fromkeys(TOKEN.findall(text)) for w in (t, "pEm->" + t))


# ---- what an expression can be, for one state ----
@functools.lru_cache(maxsize=None)
def tokens(text: str) -> List[str]:
    return moves.Expression(text, {}).t


class Known(moves.Expression):
    """moves.Expression, that also knows the enemy's kind, type and state, and what the routine keeps by them."""

    def __init__(self, text: str, tables: Dict[str, list], names: Dict[str, moves.Values]):
        self.t, self.i, self.tables = tokens(text), 0, tables
        self.names = names

    @staticmethod
    def apply(op: str, a: moves.Values, b: moves.Values) -> moves.Values:
        if op in ("==", "!=", "<", ">", "<=", ">="):
            if a is ANY or b is ANY or len(a) * len(b) > 4096:
                return frozenset((0, 1))
            do = {"==": int.__eq__, "!=": int.__ne__, "<": int.__lt__, ">": int.__gt__, "<=": int.__le__, ">=": int.__ge__}[op]
            return frozenset(int(do(x, y)) for x in a for y in b)
        if op in ("&&", "||"):
            x, y = Known.truth(a), Known.truth(b)
            return frozenset(int((p and q) if op == "&&" else (p or q)) for p in x for q in y)
        if op == "&" and (a is ANY) != (b is ANY) and (b if a is ANY else a) == frozenset((0,)):
            return frozenset((0,))
        return moves.Expression.apply(op, a, b)

    @staticmethod
    def truth(v: moves.Values) -> Set[bool]:
        return {True, False} if v is ANY else {bool(n) for n in v}

    def value(self) -> moves.Values:
        v = self.level(0)
        if self.peek() != "?":
            if self.peek() == "=":
                self.take()
                return self.value()
            return v
        self.take()
        a = self.value()
        self.take()
        b = self.value()
        said = self.truth(v)
        if said == {True}:
            return a
        if said == {False}:
            return b
        return ANY if a is ANY or b is ANY else a | b

    def unary(self) -> moves.Values:
        if self.peek() == "!":
            self.take()
            return frozenset(int(not t) for t in self.truth(self.unary()))
        if self.peek() == "~":
            self.take()
            v = self.unary()
            return ANY if v is ANY else frozenset(~n for n in v)
        return super().unary()

    def name(self, tok: str) -> moves.Values:
        if tok == "pEm" and self.peek() == "->" and self.i + 1 < len(self.t) and "pEm->" + self.t[self.i + 1] in self.names \
                and (self.i + 2 >= len(self.t) or self.t[self.i + 2] not in ("[", "->", ".", "(")):
            self.take()
            return self.names["pEm->" + self.take()]
        if tok in self.names and self.peek() not in ("[", "->", ".", "("):
            return self.names[tok]
        at = self.i
        v = super().name(tok)
        read = self.t[at:self.i]
        if v is ANY and len(read) > 1 and read[-1] in self.names and read[-2] in ("->", "."):
            return self.names[read[-1]]                                  # a field its code fills in plainly
        return v


WRITE = re.compile(r"(?:\*\s*\(\s*(?P<wide>U?LONG|U?INT|USHORT)\s*\*\s*\)\s*&\s*)?(?P<who>[A-Za-z_][\w>.\[\]()*& -]*?)(?:->|\.)"
                   r"Routine_(?P<n>[01])\s*(?P<op>\+\+|--|\+=|-=|\|=|&=|=(?!=))\s*(?P<v>[^;]*)")
TYPE = re.compile(r"\bpEm\s*->\s*Type\s*(\|=|&=|=(?!=))\s*([^;]*)")
THROUGH = re.compile(r"&\s*[\w().*>\[\]-]*?(?:->|\.)\s*([A-Za-z_]\w*)\s*(?:=(?!=)|[,)])")
SPAWN = re.compile(r"(?:(\w+)\s*=\s*(?:\(\w+\s*\*\)\s*)?)?\b\w*Set_enemy_work\s*\(\s*(0x[0-9A-Fa-f]+)")
CALL = re.compile(r"\b([A-Za-z_]\w*)\s*(\(|\[)")
ASSIGN = re.compile(r"(?:^|[;{}(,]|\s)(?:\w+\s+)*?([A-Za-z_]\w*)\s*(\+\+|--|[-+|&^*/]=|<<=|>>=|=(?!=))\s*([^;]*)")
FIELD = re.compile(r"(?:->|\.)\s*([A-Za-z_]\w*)\s*(\+\+|--|[-+|&^*/]=|<<=|>>=|=(?!=))\s*([^;]*)")


def indexes(code: str, at: int) -> Tuple[List[str], int]:
    """The [..] groups from `at`, and where they end."""
    out = []
    while at < len(code) and code[at] == "[":
        depth, start = 0, at
        while at < len(code):
            depth += {"[": 1, "]": -1}.get(code[at], 0)
            at += 1
            if not depth:
                break
        out.append(code[start + 1:at - 1])
        while at < len(code) and code[at].isspace():
            at += 1
    return out, at


def arguments(code: str, at: int) -> List[str]:
    """What a call is handed, from its opening bracket."""
    out, depth, start = [], 0, at + 1
    for i in range(at, len(code)):
        depth += {"(": 1, "[": 1, ")": -1, "]": -1}.get(code[i], 0)
        if (code[i] == "," and depth == 1) or not depth:
            out.append(code[start:i])
            start = i + 1
            if not depth:
                break
    return out


def entries(text: str):
    """A table's body as names, nested as it is."""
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
            names = TOKEN.findall(tok)
            out.append(names[-1] if names else "")
    return out[0] if out else []


def leaves(v) -> List[str]:
    return [n for x in v for n in leaves(x)] if isinstance(v, list) else [v]


class Routine(NamedTuple):
    file: str
    name: str
    code: str                        # its body
    tree: List[tuple]
    jumps: bool
    tables: Dict[str, list]          # its own tables, over its file's
    params: List[str]
    locals: List[Tuple[str, str, str]]    # what it keeps in names of its own: name, operator, value


class Parts(NamedTuple):
    writes: List["re.Match[str]"]
    types: List["re.Match[str]"]
    spawns: List["re.Match[str]"]
    runs: List[Tuple[str, str]]
    jumps: List[Tuple[Tuple[str, str], List[str]]]


class Enemy:
    """One enemy's source, ready to walk."""

    def __init__(self, files: Dict[str, List["sort.Chunk"]], others: FrozenSet[str] = frozenset(),
                 saved: FrozenSet[str] = frozenset()):
        self.routines: Dict[Tuple[str, str], Routine] = {}
        self.jumps: Dict[Tuple[str, str], list] = {}
        numbers = {f: moves.tables_of(cs) for f, cs in files.items()}
        every = {k: v for t in numbers.values() for k, v in t.items()}
        for f, cs in files.items():
            for c in cs:
                code = _PREPROCESSOR.sub(" ", blank(c.text))
                if c.is_function and "{" in code:
                    at = code.index("{")
                    body = code[at + 1:code.rindex("}")]
                    walk = Block(body + "}")
                    tables = {**every, **numbers[f], **moves.local_tables(c)}
                    kept = [m.groups() for m in ASSIGN.finditer(body)
                            if m.group(1) not in tables and not body[:m.start(1)].rstrip().endswith(("->", "."))]
                    self.routines[f, c.name] = Routine(f, c.name, body, walk.many(), walk.jumps, tables,
                                                       [(TOKEN.findall(x) or [""])[-1] for x in arguments(code, code.index("("))], kept)
                elif c.name and "=" in code and "{" in code:
                    self.jumps[f, c.name] = entries(code.split("=", 1)[1])
        self.where: Dict[str, List[str]] = defaultdict(list)
        for f, n in [*self.routines, *self.jumps]:
            self.where[n].append(f)
        self.fields = {**self._fields(others), **{n: frozenset() for n in saved}}
        self.handed = self._handed()
        self.reads = self._reads()
        self.kept: Dict[tuple, tuple] = {}
        self.values: Dict[tuple, moves.Values] = {}
        self.parts: Dict[Tuple[str, str], Parts] = {}

    def find(self, name: str, file: str) -> Optional[Tuple[str, str]]:
        at = self.where.get(name)
        return None if not at else (file, name) if file in at else (at[0], name)

    def _fields(self, others: FrozenSet[str]) -> Dict[str, moves.Values]:
        """What each field its code fills in can hold: 0 as it starts, and what it's given. One other sources write, or
        written through a pointer, is left out: only the game knows it."""
        found: Dict[str, moves.Values] = {}
        loose = set(others)
        for r in self.routines.values():
            for m in THROUGH.finditer(r.code):                           # *(LONG*)&pEm->Timer0 = ..: its neighbours too
                stem = m.group(1).rstrip("0123456789")
                loose |= {m.group(1), *(f"{stem}{n}" for n in range(8) if stem != m.group(1))}
        for r in self.routines.values():
            for m in FIELD.finditer(r.code):
                name, op, v = m.groups()
                if name in ("Type", "Id") or name in loose or name.startswith("Routine_"):
                    continue
                if re.search(r"\bRoutine_[0-3]\b", v):                    # an earlier state: it adds none
                    found.setdefault(name, frozenset())
                    continue
                got = Known(v, r.tables, {}).value() if op == "=" else ANY
                old = found.get(name, frozenset())
                found[name] = ANY if got is ANY or old is ANY else old | got | {0}
        return {k: v for k, v in found.items() if v is not ANY}

    def _handed(self) -> Dict[Tuple[str, str], Dict[str, moves.Values]]:
        """What each routine's own callers hand it, when they all say it plainly."""
        out: Dict[Tuple[str, str], Dict[str, moves.Values]] = {}
        for r in self.routines.values():
            for m in CALL.finditer(r.code):
                key = self.find(m.group(1), r.file) if m.group(2) == "(" else None
                if key not in self.routines or not self.routines[key].params:
                    continue
                given = arguments(r.code, m.end() - 1)
                into = out.setdefault(key, {})
                for name, text in zip(self.routines[key].params, given):
                    got = Known(text, r.tables, self.fields).value()
                    old = into.get(name, frozenset())
                    into[name] = ANY if got is ANY or old is ANY else old | got
        listed = {n for rows in self.jumps.values() for n in leaves(rows)}
        return {k: {n: v for n, v in names.items() if v is not ANY} for k, names in out.items() if k[1] not in listed}

    READS = {"Id": re.compile(r"\bId\b"), "Type": re.compile(r"\bType\b"), "r0": re.compile(r"\bRoutine_0\b"), "r1": re.compile(r"\bRoutine_1\b")}
    PLAIN = re.compile(r"\*\s*\(\s*U?LONG\s*\*\s*\)\s*&\s*\w+->Routine_0\s*=\s*(?:0[xX])?\w+\s*;")

    def _reads(self) -> Dict[Tuple[str, str], FrozenSet[str]]:
        """Which of kind, type and state each routine, or one it runs, looks at."""
        own, on = {}, {}
        for k, r in self.routines.items():
            code = self.PLAIN.sub(" ", r.code)
            has = {n for n, look in self.READS.items() if look.search(code)}
            own[k] = has | ({"r0", "r1"} if has & {"r0", "r1"} else set())
            names = {n for word in set(TOKEN.findall(r.code)) for n in [self.find(word, k[0])] if n}
            on[k] = {n for n in names if n in self.routines} | \
                    {to for n in names if n in self.jumps for x in leaves(self.jumps[n]) for to in [self.find(x, n[0])] if to in self.routines}
        changed = True
        while changed:
            changed = False
            for k in own:
                more = own[k].union(*(own.get(o, set()) for o in on[k]))
                if more != own[k]:
                    own[k], changed = more, True
        self.leads = {k: set(v) for k, v in on.items()}                   # all it can run, for one that comes round again
        changed = True
        while changed:
            changed = False
            for k, v in self.leads.items():
                more = v.union(*(self.leads[o] for o in v))
                if len(more) > len(v):
                    self.leads[k], changed = more, True
        return {k: frozenset(v) for k, v in own.items()}

    def part(self, file: str, code: str) -> "Parts":
        """What a statement does, read once."""
        if (file, code) not in self.parts:
            runs, jumps = [], []
            for m in CALL.finditer(code):
                key = self.find(m.group(1), file)
                if key and m.group(2) == "(":
                    runs.append(key)
                elif key in self.jumps:
                    at, end = indexes(code, m.end() - 1)
                    if code[end:end + 1] == "(":
                        jumps.append((key, at))
            # one handed on by its name: called when the time comes
            for name in re.findall(r"(?:=|,|\()\s*&?\s*([A-Za-z_]\w*)\s*(?=[;,)])", code):
                key = self.find(name, file)
                if key in self.routines:
                    runs.append(key)
            self.parts[file, code] = Parts(list(WRITE.finditer(code)), list(TYPE.finditer(code)), list(SPAWN.finditer(code)),
                                           list(dict.fromkeys(runs)), jumps)
        return self.parts[file, code]

    @functools.cached_property
    def start(self) -> Optional[Tuple[str, str]]:
        by_name = [k for k in self.routines if k[1] == "EM_MAIN"]
        for k, r in self.routines.items():
            if re.search(r"\w*routine_0\s*\[\s*pEm->Routine_0\s*\]\s*\(", r.code, re.I):
                by_name.append(k)
        return by_name[0] if by_name else None


class At(NamedTuple):
    """Where an enemy's state stands as its code runs: a number, None for one the source doesn't tell, SAME for one the
    routine never looks at."""
    type: Optional[int]
    r0: Optional[int]
    r1: Optional[int]


SAME = -1
End = Tuple[str, At]                             # on, break, continue or out, and the state it ends with


@functools.lru_cache(maxsize=None)
def calls_in(code: str, who: str) -> bool:
    """Whether this name only ever holds an enemy the routine has just called in."""
    name = (TOKEN.findall(who) or [""])[-1]
    given = re.findall(rf"(?<![\w>.])(?:\w+\s*\*\s*)?{name}\s*=(?!=)\s*([^;]*)", code)
    return bool(given) and all(re.search(r"Set_enemy_work\b", v) for v in given)


class Turn:
    """All one routine runs from one state: the statements passed, the states it leaves, the enemies it calls in."""

    def __init__(self, enemy: Enemy, kind: Optional[int], player: bool = False, under: FrozenSet[Tuple[str, str]] = frozenset()):
        self.e, self.kind, self.player, self.under = enemy, kind, player, under
        self.passed: Set[tuple] = set()
        self.pushed: Set[Tuple[Optional[int], Optional[int]]] = set()    # the states it gives another of its sort
        self.abroad: Set[Tuple[Optional[int], Optional[int]]] = set()    # and any enemy in the room
        self.calls_in: Set[Tuple[int, moves.Values, FrozenSet[Tuple[int, int]]]] = set()
        self.left: Set[At] = set()

    def run(self, key: Tuple[str, str], at: At) -> Set[At]:
        """Its statements, and what the state is after it."""
        if key in self.under:
            return {at}
        look = self.e.reads[key]
        player = self.player or bool(PLAYERS_TURN.search(key[1]))
        kind = self.kind if "Id" in look else None
        seen = At(*(v if n in look else SAME for n, v in zip(("Type", "r0", "r1"), at)))
        name = (key, player, kind, seen)
        got = self.e.kept.get(name)
        if not got:
            got = Turn(self.e, self.kind, player, self.under | {key})
            r = self.e.routines[key]
            got.passed.add(key)
            got.left = {t for _, t in got.many(r, r.tree, seen, got.locals(r, seen))}
            if not self.under & self.e.leads[key]:
                self.e.kept[name] = got
        self.passed |= got.passed
        self.pushed |= got.pushed
        self.abroad |= got.abroad
        self.calls_in |= got.calls_in
        return {At(*(old if new == SAME else new for new, old in zip(t, at))) for t in got.left}

    def names(self, at: At, kept: Dict[str, moves.Values]) -> Dict[str, moves.Values]:
        out = dict(kept)
        if not self.player:                                                # on the player's turn pEm is the player
            for n, v in (("pEm->Id", self.kind), ("pEm->Type", at.type), ("pEm->Routine_0", at.r0), ("pEm->Routine_1", at.r1)):
                out[n] = ANY if v is None or v == SAME else frozenset((v,))
        return out

    def locals(self, r: Routine, at: At) -> Dict[str, moves.Values]:
        names = self.names(at, {**self.e.fields, **self.e.handed.get((r.file, r.name), {})})
        for _ in range(2):                                                # one kept by another needs a second look
            found: Dict[str, moves.Values] = {}
            for name, op, v in r.locals:
                got = self.value(r, v, names) if op == "=" else ANY
                old = found.get(name, frozenset())
                found[name] = ANY if got is ANY or old is ANY else old | got
            names.update(found)
        return names

    def many(self, r: Routine, tree: List[tuple], at: At, kept) -> Set[End]:
        on, out = {at}, set()
        for s in tree:
            ends = {e for t in on for e in self.one(r, s, t, kept)}
            on = {t for how, t in ends if how == "on"}
            out |= {e for e in ends if e[0] != "on"}
            if not on:
                break
        return out | {("on", t) for t in on}

    def value(self, r: Routine, text: str, names) -> moves.Values:
        """Known's, once for each set of what the text names."""
        said = tuple(names.get(w, 0) for w in words(text))
        at = (r.file, r.name, text, said)
        if at not in self.e.values:
            self.e.values[at] = Known(text, r.tables, names).value()
        return self.e.values[at]

    def chosen(self, r: Routine, text: str, names) -> moves.Values:
        """What picks a way on: anything, when nothing the reader found fits. A way is never closed for want of a value."""
        return self.value(r, text, names) or ANY

    def one(self, r: Routine, s: tuple, at: At, kept) -> Set[End]:
        what = s[0]
        if what == "block":
            return self.many(r, s[1], at, kept)
        if what == "case":
            return {("on", at)}
        if what == "do":
            self.passed.add((r.file, r.name, s[2]))
            return {("on", t) for t in self.do(r, s[1], at, kept)}
        out: Set[End] = set()
        for t in self.do(r, s[1], at, kept):
            if what == "if":
                for yes in Known.truth(self.chosen(r, s[1], self.names(t, kept))):
                    out |= self.one(r, s[2] if yes else s[3], t, kept)
            elif what == "loop":
                out |= {("on", t)} | {("on" if how in ("break", "continue") else how, x) for how, x in self.one(r, s[2], t, kept)}
            elif what == "switch":
                out |= self.switch(r, s, t, kept)
            else:
                out.add(("on" if what == "goto" or (what == "return" and r.jumps) else "out" if what == "return" else what, t))
        return out

    def switch(self, r: Routine, s: tuple, at: At, kept) -> Set[End]:
        names = self.names(at, kept)
        v = self.chosen(r, s[1], names)
        body = s[2][1] if s[2][0] == "block" else [s[2]]
        cases = [(i, None if c[1] is None else self.value(r, c[1], names), c[1] is None) for i, c in enumerate(body) if c[0] == "case"]
        go = [i for i, c, other in cases if not other and (c is ANY or v is ANY or c & v)]
        ends: Set[End] = set()
        if v is ANY or not v <= set().union(*(c for _, c, _ in cases if c), set()):
            others = [i for i, _, other in cases if other]
            go += others
            ends = set() if others else {("on", at)}
        for i in go:
            ends |= {("on" if how == "break" else how, t) for how, t in self.many(r, body[i:], at, kept)}
        return ends

    def do(self, r: Routine, code: str, at: At, kept) -> Set[At]:
        p = self.e.part(r.file, code)
        on = {at}
        if not any(p):
            return on
        if p.runs or p.jumps or p.spawns:
            for m in p.spawns:
                self.call_in(r, m, self.names(at, kept))
            for key in p.runs:
                on = {t for x in on for t in self.run(key, x)}
            for key, index in p.jumps:
                on = {t for x in on for t in self.jump(r, key, index, x, kept)}
        for m in p.writes:
            on = {t for x in on for t in self.write(r, m, x, kept)}
        if not self.player:
            for m in p.types:
                on = {t for x in on for t in self.retype(r, m, x, kept)}
        return on

    def jump(self, r: Routine, key: Tuple[str, str], index: List[str], at: At, kept) -> Set[At]:
        names, rows = self.names(at, kept), [self.e.jumps[key]]
        if not self.player and any(n is None and f"Routine_{i}" in text for text in index for i, n in enumerate(at[1:])):
            return {at}                                                   # a state nothing tells: "unsure" tries them all
        for text in index:
            v = self.chosen(r, text, names)
            rows = [x for row in rows if isinstance(row, list) for i, x in enumerate(row) if v is ANY or i in v]
        to = {self.e.find(name, key[0]) for name in leaves(rows)}
        out = {t for k in to if k in self.e.routines for t in self.run(k, at)}
        return out or {at}

    def retype(self, r: Routine, m: "re.Match[str]", at: At, kept) -> Set[At]:
        names = self.names(at, kept)
        v, now = self.value(r, m.group(2), names), names["pEm->Type"]
        if m.group(1) != "=":
            v = Known.apply(m.group(1)[0], now, v) if now is not ANY and v is not ANY else ANY
        return {at} if v is ANY else {at._replace(type=n & 0x7FFF) for n in v}

    def write(self, r: Routine, m: "re.Match[str]", at: At, kept) -> Set[At]:
        who, wide, n, op, text = m.group("who"), m.group("wide"), int(m.group("n")), m.group("op"), m.group("v")
        me = re.search(r"\bpEm$", who.strip()) is not None
        if self.player or PLAYER.search(who) or self.called(r, who):      # call_in reads those it calls in
            return {at}
        names = self.names(at, kept)
        v = self.value(r, text, names) if op == "=" else ANY
        now = at.r1 if n else at.r0
        if op != "=" and now not in (None, SAME):
            by = frozenset((1,)) if op in ("++", "--") else self.value(r, text, names)
            if by is ANY and re.search(r"Joint_move|Mot_play|Cdir_ck", text):
                by = frozenset((0, 1))
            v = ANY if by is ANY or op not in ("++", "--", "+=", "-=") else frozenset(now + (-y if op[0] == "-" else y) for y in by)
        if v == frozenset():
            if wide and wide != "USHORT":
                return set()                                              # back to one it was in already: walked from there
            v = ANY
        if wide and wide != "USHORT":
            to = {(None, None)} if v is ANY else {(x & 0xFF, x >> 8 & 0xFF) for x in v}
        else:
            half = {None} if v is ANY else {x & 0xFF for x in v}
            to = {(at.r0, x) if n else (x, at.r1) for x in half}
        if me:
            return {At(at.type, a, b) for a, b in to}
        into = self.pushed if MATE.search(who.strip()) else self.abroad
        into |= {(None if a == SAME else a, None if b == SAME else b) for a, b in to}
        return {at}

    @staticmethod
    def called(r: Routine, who: str) -> bool:
        return calls_in(r.code, who)

    def call_in(self, r: Routine, m: "re.Match[str]", names) -> None:
        var, kind = m.group(1), int(m.group(2), 16)
        types: moves.Values = frozenset()
        states: Set[Tuple[int, int]] = set()
        if var:
            for t in re.finditer(rf"\b{var}->Type\s*=(?!=)\s*([^;]*);", r.code):
                got = self.value(r, t.group(1), names)
                types = ANY if got is ANY or types is ANY else types | got
            for t in re.finditer(rf"&\s*{var}->Routine_0\s*=(?!=)\s*([^;]*);", r.code):
                states |= {(n & 0xFF, n >> 8 & 0xFF) for n in self.value(r, t.group(1), names) or ()}
        self.calls_in.add((kind, types or ANY, frozenset(states)))


# ---- how an enemy starts: the rooms ----
class Rooms(NamedTuple):
    placed: Dict[Tuple[int, int], Set[str]]              # kind, type -> the rooms that place it
    told: Dict[Tuple[int, int, int, int], Set[str]]      # kind, type, and the state a script gives it -> rooms


def commands(section: bytes) -> Iterable[List[Tuple[int, bytes]]]:
    """The script's routines, each a list of its commands."""
    if len(section) < 2:
        return
    first = struct.unpack_from("<H", section, 0)[0]
    if first < 2 or first > len(section) or first & 1:
        return
    starts = sorted({s for s in struct.unpack_from(f"<{first // 2}H", section, 0) if first <= s < len(section)})
    for start, end in zip(starts, starts[1:] + [len(section)]):
        out, p = [], start
        while p < end:
            size = rdt.RE2_OP_SIZES[section[p]] if section[p] < len(rdt.RE2_OP_SIZES) else 0
            if size <= 0 or p + size > end:
                break
            out.append((section[p], section[p:p + size]))
            p += size
            if section[p - size] == 0x01:
                break
        yield out


def read_room(sections: Iterable[bytes], room: str, into: Rooms) -> None:
    routines = [r for s in sections for r in commands(s)]
    here: Dict[int, Set[Tuple[int, int]]] = defaultdict(set)              # by its number in the room
    for r in routines:
        for op, d in r:
            if op in (0x44, 0x8E):
                kind, type_ = d[3], struct.unpack_from("<H", d, 4)[0] & 0x7FFF     # ROOM.C: the top bit is kept from its code
                here[struct.unpack_from("b", d, 2)[0]].add((kind, type_))
                into.placed.setdefault((kind, type_), set()).add(room)
                motion = struct.unpack_from("<H", d, 18)[0]
                if motion:
                    into.told.setdefault((kind, type_, 4, (motion >> 8) - 1 & 0xFF), set()).add(room)
    for r in routines:
        who: Optional[int] = None
        r0: Set[int] = {1}
        types: Set[int] = set()
        for op, d in r:
            if op == 0x2E:                                                # Work_set
                who, r0, types = (d[2] if d[1] == 3 else -2), {1}, set()
                continue
            if who == -2:                                                 # the player, her partner or a thing
                continue
            got: Set[Tuple[int, int]] = set()
            if op == 0x34 and d[1] in (2, 3, 7):                          # Member_set: Routine_0, Routine_1, Type
                v = struct.unpack_from("<h", d, 2)[0]
                if d[1] == 7:
                    types.add(v & 0x7FFF)
                elif d[1] == 2:
                    r0 = {v & 0xFF}
                    got = {(v & 0xFF, 0)}
                else:
                    got = {(n, v & 0xFF) for n in r0}
            elif op == 0x3F:                                              # Plc_motion
                got = {(4, d[1])}
            elif op == 0x40:                                              # Plc_dest
                got = {(4, d[2])}
            elif op == 0x42:                                              # Plc_ret
                got = {(1, 0)}
            for kind, type_ in (here.get(who, set()) if who is not None else set().union(*here.values(), set())):
                for t in types or {type_}:
                    for a, b in got or ({(1, 0)} if op == 0x34 and d[1] == 7 else set()):
                        into.told.setdefault((kind, t, a, b), set()).add(room)


def room_name(path: str) -> str:
    m = re.search(r"ROOM(\w)(\w\w)(\w)\.RDT$", path, re.I)
    return f"{m.group(1)}-{m.group(2).upper()}" if m else Path(path).stem


def read_discs(discs: List[Path]) -> Rooms:
    found = Rooms({}, {})
    for disc in discs:
        iso = rdt.Ps1IsoReader(disc)
        try:
            for rel, lba, size in iso.iter_files():
                if rel.upper().endswith(".RDT") and size >= 128:
                    data = iso.read_extent(lba, size)
                    read_room([rdt.rdt_section(data, 16), rdt.rdt_section(data, 17)], room_name(rel), found)
        finally:
            iso.close()
    return found


# ---- from every start to everywhere it leads ----
class World:
    def __init__(self, bio2: Path, rooms: Rooms):
        self.bio2, self.rooms = bio2, rooms
        self.enemies: Dict[str, Enemy] = {}
        self.turns: Dict[State, Turn] = {}

    @functools.cached_property
    def shared(self) -> FrozenSet[str]:
        """The fields the rest of the game writes: a hit, a script, the floor."""
        out = {"Damage_no"}
        for path in self.bio2.glob("*.C"):
            if not re.match(r"EM[1-3][0-9A-F]", path.name):
                code = blank(path.read_bytes().decode("utf-8", errors="replace"))
                out |= {m.group(1) for m in FIELD.finditer(code)} | {m.group(1) for m in THROUGH.finditer(code)}
        return frozenset(out)

    @functools.cached_property
    def saved(self) -> FrozenSet[str]:
        """The fields that only ever hold a state an enemy was in, whoever writes them."""
        states, others = set(), set()
        for path in self.bio2.glob("*.C"):
            for m in FIELD.finditer(blank(path.read_bytes().decode("utf-8", errors="replace"))):
                (states if re.search(r"\bRoutine_0\b", m.group(3)) and m.group(2) == "=" else others).add(m.group(1))
        return frozenset(n for n in states - others if not n.startswith("Routine_") and n not in ("Type", "Id"))

    def enemy(self, group: str) -> Enemy:
        if group not in self.enemies:
            self.enemies[group] = Enemy(moves.source(self.bio2, group), self.shared, self.saved)
        return self.enemies[group]

    def turn(self, state: State) -> Turn:
        if state not in self.turns:
            e = self.enemy(moves.group_of(state.kind))
            t = Turn(e, state.kind)
            if e.start:
                t.left = t.run(e.start, At(state.type, state.r0, state.r1))
            self.turns[state] = t
        return self.turns[state]

    def contexts(self, group: str) -> List[Tuple[int, int]]:
        return [(k, t) for k, t in self.rooms.placed if moves.group_of(k) == group]

    def beside(self, kind: int, type_: int) -> List[Tuple[int, int]]:
        """Those placed in the same rooms."""
        rooms = self.rooms.placed.get((kind, type_)) or \
            set().union(*(v for (k, _), v in self.rooms.placed.items() if k == kind), set())
        return [c for c, at in self.rooms.placed.items() if at & rooms]

    def after(self, state: State, unsure: bool) -> Set[Tuple[State, str]]:
        t = self.turn(state)
        out: Set[Tuple[State, str]] = set()

        def states(k: int, n: Optional[int], r0: Optional[int], r1: Optional[int], why: str) -> None:
            if unsure or None not in (r0, r1):
                out.update((State(k, n, a, b), why) for a in (range(9) if r0 is None else (r0,))
                           for b in (range(40) if r1 is None else (r1,)))
        for x in t.left:
            states(state.kind, x.type, x.r0, x.r1, "its own")
        for r0, r1 in t.pushed:
            states(state.kind, state.type, r0, r1, "another of its sort")
        if t.abroad and state.type is not None:
            for k, n in self.beside(state.kind, state.type):
                for r0, r1 in t.abroad:
                    states(k, n, r0, r1, "set by the one beside it")
        for kind, types, given in t.calls_in:
            known = {n for k, n in self.rooms.placed if k == kind} or {0}
            for n in (known if types is ANY else types):
                out |= {(State(kind, n & 0x7FFF, a, b), "called in") for a, b in given or {(0, 0)}}
        return out

    def follow(self, seeds: Iterable[Seed], unsure: bool = False) -> Dict[State, Tuple[Optional[State], str]]:
        """Every state they lead to, each with the one before it."""
        came: Dict[State, Tuple[Optional[State], str]] = {}
        todo: List[State] = []
        hurt: Set[Tuple[int, int]] = set()

        def add(s: State, before: Optional[State], why: str) -> None:
            if s in came:
                return
            came[s] = (before, why)
            todo.append(s)
            if (s.kind, s.type) not in hurt:
                hurt.add((s.kind, s.type))
                for w in WEAPONS:
                    add(State(s.kind, s.type, 2, w), s, f"hit by {w}")
                    add(State(s.kind, s.type, 3, w), s, f"killed by {w}")

        for seed in seeds:
            add(seed.state, None, seed.why)
        while todo:
            s = todo.pop(0)
            for to, why in sorted(self.after(s, unsure), key=lambda x: (x[0], x[1])):
                add(to, s, why)
        return came


class Reached(NamedTuple):
    tier: str
    route: List[str]
    rooms: Set[str]


def said(state: State, why: str) -> str:
    return f"{why} {state.r0}:{state.r1}"


class Run(NamedTuple):
    group: str
    tier: str
    seeds: List[Seed]
    rooms: Optional[List[Set[str]]]                                          # each start's, or None: all at once


RUN = 6                                                                      # starts to a walk at most, when it's shared out


class Reach:
    """How each statement of an enemy is reached, the plainest way first."""

    def __init__(self, world: World):
        self.w = world
        self.ways: Dict[str, Dict[tuple, Reached]] = {}

    def seeds(self, group: str, tier: str) -> List[Tuple[Seed, Set[str]]]:
        here = {k: v for k, v in self.w.rooms.placed.items() if moves.group_of(k[0]) == group}
        if tier == PLAY:
            return [(Seed(State(k, t, 0, 0), f"placed as {k:02X}/{t:X}"), at) for (k, t), at in sorted(here.items())]
        if tier == SCRIPT:
            return [(Seed(State(k, t, a, b), f"a script, {k:02X}/{t:X}"), at)
                    for (k, t, a, b), at in sorted(self.w.rooms.told.items()) if moves.group_of(k) == group]
        kinds = {k for k, _ in here} or {int(group[2:], 16)}
        return [(Seed(State(k, t, 0, 0), f"if placed as {k:02X}/{t:X}"), set()) for k in sorted(kinds) for t in range(64) if (k, t) not in here]

    @functools.cached_property
    def callers(self) -> Dict[str, List[str]]:
        """Which enemies call in which others."""
        out: Dict[str, List[str]] = defaultdict(list)
        for g in moves.groups(self.w.bio2):
            for r in self.w.enemy(g).routines.values():
                to = {moves.group_of(int(m.group(2), 16)) for m in SPAWN.finditer(r.code)}
                if any(not re.search(r"\bpEm$", m.group("who").strip()) and not MATE.search(m.group("who").strip())
                       and not PLAYER.search(m.group("who"))
                       and not Turn.called(r, m.group("who")) for m in WRITE.finditer(r.code)):
                    to |= {moves.group_of(k) for kind, n in self.w.contexts(g) for k, _ in self.w.beside(kind, n)}
                for one in to - {g}:
                    if g not in out[one]:
                        out[one].append(g)
        return out

    def runs(self, group: str, tier: str) -> List[Run]:
        """The walks that make up a tier. One start at a time where rooms count, those of a kind in one walk: they share
        most of what they do."""
        seeds = self.starts(group, tier)
        if tier in (UNPLACED, UNSURE):
            return [Run(group, tier, [s for s, _ in seeds], None)] if seeds else []
        by: Dict[int, List[Tuple[Seed, Set[str]]]] = defaultdict(list)
        for s in seeds:
            by[s[0].state.kind].append(s)
        return [Run(group, tier, [s for s, _ in some[i:i + RUN]], [at for _, at in some[i:i + RUN]])
                for some in by.values() for i in range(0, len(some), RUN)]

    def mates(self, group: str, tier: str, pushed: Set[Tuple[int, int]]) -> List[Run]:
        """The states one of a sort gives another, given to each of the sort there is."""
        by: Dict[Tuple[int, int], List[Seed]] = defaultdict(list)
        for i, (k, t) in enumerate(sorted(self.w.contexts(group))):
            by[k, i // RUN] += [Seed(State(k, t, a, b), f"another of its sort, {k:02X}/{t:X}") for a, b in sorted(pushed)]
        return [Run(group, tier, seeds, None) for seeds in by.values() if seeds]

    def starts(self, group: str, tier: str) -> List[Tuple[Seed, Set[str]]]:
        of = [group] + [g for g in self.callers.get(group, []) if tier in (PLAY, SCRIPT)]
        return [s for g in of for s in self.seeds(g, PLAY if tier == UNSURE else tier)]

    def walk(self, run: Run) -> Tuple[Dict[tuple, Reached], Set[Tuple[int, int]]]:
        """(file, routine, statement) and (file, routine) -> how these starts get there; and the states given to others."""
        out: Dict[tuple, Reached] = {}
        pushed: Set[Tuple[int, int]] = set()
        for some, rooms in [([s], at) for s, at in zip(run.seeds, run.rooms)] if run.rooms else [(run.seeds, set())]:
            came = self.w.follow(some, run.tier == UNSURE)
            for state in came:
                if moves.group_of(state.kind) == run.group:
                    turn = self.w.turn(state)
                    way = Reached(run.tier, self.route(came, state), rooms)
                    for spot in turn.passed:
                        self.better(out, spot, way)
                    pushed |= {p for p in turn.pushed if None not in p}
        return out, pushed

    @staticmethod
    def better(out: Dict[tuple, Reached], spot: tuple, way: Reached) -> None:
        old = out.get(spot)
        if old is None:
            out[spot] = way
        elif TIERS.index(way.tier) < TIERS.index(old.tier):
            out[spot] = way
        elif old.tier == way.tier:
            best = min(old, way, key=lambda x: (x.route[0].startswith("another of its sort"), len(x.route), x.route))
            rooms = old.rooms if way.rooms <= old.rooms else old.rooms | way.rooms
            if best is not old or rooms is not old.rooms:
                out[spot] = Reached(best.tier, best.route, rooms)

    def share(self, runs: List[Run]) -> Dict[Tuple[str, str], Set[Tuple[int, int]]]:
        """Walks them, at the same time where the system can, and keeps the plainest way to each statement."""
        global _shared
        jobs = min(os.cpu_count() or 1, 8) if "fork" in multiprocessing.get_all_start_methods() else 1
        if jobs > 1 and len(runs) > 1:
            _shared = self
            with multiprocessing.get_context("fork").Pool(jobs) as pool:
                done = pool.map(_walk, runs, 1)
        else:
            done = [self.walk(r) for r in runs]
        pushed: Dict[Tuple[str, str], Set[Tuple[int, int]]] = defaultdict(set)
        for run, (got, given) in sorted(zip(runs, done), key=lambda x: TIERS.index(x[0].tier)):
            pushed[run.group, run.tier] |= given
            for spot, way in got.items():
                self.better(self.ways.setdefault(run.group, {}), spot, way)
        return pushed

    def find(self, wanted: Dict[str, Set[tuple]]) -> None:
        """Walks each enemy until every statement asked for is found, or there is no way left to try."""
        def left(tiers: Tuple[str, ...]) -> List[str]:
            return [g for g, at in wanted.items() if not at or any(s not in self.ways.get(g, {}) or self.ways[g][s].tier not in tiers for s in at)]
        self.callers                                                       # read once, before the work is shared out
        for g in wanted:
            self.w.enemy(g).start
        given = self.share([r for g in wanted for t in (PLAY, SCRIPT) for r in self.runs(g, t)])
        for tier in (PLAY, SCRIPT):
            known: Dict[str, Set[Tuple[int, int]]] = defaultdict(set)
            more = {g: given.get((g, tier), set()) for g in left((PLAY,) if tier == PLAY else (PLAY, SCRIPT))}
            while any(more.values()):                                      # and what those give in their turn
                for g, p in more.items():
                    known[g] |= p
                got = self.share([r for g, p in more.items() for r in self.mates(g, tier, p)])
                more = {g: got.get((g, tier), set()) - known[g] for g in more}
        for tier in (UNPLACED, UNSURE):
            self.share([r for g in left(TIERS[:TIERS.index(tier)]) for r in self.runs(g, tier)])

    def group(self, group: str) -> Dict[tuple, Reached]:
        if group not in self.ways:
            self.find({group: set()})
        return self.ways.get(group, {})

    @staticmethod
    def route(came, state: State) -> List[str]:
        out: List[str] = []
        at: Optional[State] = state
        while at is not None:
            before, why = came[at]
            out.append(said(at, why))
            at = before
        return out[::-1]


_shared: Optional[Reach] = None


def _walk(run: Run) -> Tuple[Dict[tuple, Reached], Set[Tuple[int, int]]]:
    return _shared.walk(run)


def statements(tree: List[tuple]) -> Iterable[Tuple[int, str]]:
    for s in tree:
        if s[0] == "do":
            yield s[2], s[1]
        elif s[0] == "block":
            yield from statements(s[1])
        elif s[0] == "if":
            yield from statements([s[2], s[3]])
        elif s[0] in ("switch", "loop"):
            yield from statements([s[2]])


def spots(e: Enemy, names: Iterable[str], numbers: Set[int]) -> List[tuple]:
    """Where the routines play one of these moves; the routines themselves when the source doesn't say it plainly."""
    out, whole = [], []
    for (f, n), r in e.routines.items():
        if n not in names:
            continue
        whole.append((f, n))
        for at, code in statements(r.tree):
            for m in moves.SET.finditer(code if code.endswith(";") else code + ";"):
                v = Known((m.group(2) if m.group(1) else m.group(4)) or "", r.tables, e.fields).value()
                if v is not ANY and {x & 0xFF for x in v} & numbers:
                    out.append((f, n, at))
    return out or whole


class Verdict(NamedTuple):
    job: "sort.Job"
    tier: str
    route: List[str]
    rooms: Set[str]


def where(reach: Reach, job: "sort.Job") -> List[tuple]:
    e = reach.w.enemy(job.group)
    if job.unplayed:
        return spots(e, {*job.parts, job.root}, {n for _, n in job.unplayed})
    return [k for k in e.routines if k[1] == job.root]


def judge(reach: Reach, job: "sort.Job") -> Verdict:
    ways, at = reach.group(job.group), where(reach, job)
    got = [ways[s] for s in at if s in ways]
    if not got:
        return Verdict(job, NEVER, [], set())
    best = min(got, key=lambda r: (TIERS.index(r.tier), r.route[0].startswith("another of its sort"), len(r.route), -len(r.rooms)))
    return Verdict(job, best.tier, best.route, set().union(*(r.rooms for r in got if r.tier == best.tier)))


def show(v: Verdict) -> str:
    clip = ", ".join(f"{b}:{n}" for b, n in v.job.unplayed)
    rooms = sorted(v.rooms)
    where = f"  {len(rooms)} rooms: {', '.join(rooms[:6])}{' ..' if len(rooms) > 6 else ''}" if rooms else ""
    way = f"\n      {' > '.join(v.route)}" if v.route else ""
    return f"  {v.tier:8} {v.job.group}:{v.job.root} ({v.job.category}){'  move ' + clip if clip else ''}{where}{way}"


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("bio2", type=Path)
    ap.add_argument("only", nargs="?", default="")
    ap.add_argument("--all", action="store_true", help="the open behaviours whose moves we have as well")
    ap.add_argument("--disc", type=Path, action="append", default=[])
    args = ap.parse_args()
    discs = [d for d in args.disc or rdt.default_discs(PLUGIN.parent) if d.is_file()]
    if not discs:
        print("No RE2 disc found: pass --disc X.bin", file=sys.stderr)
        return 1
    reach = Reach(World(args.bio2, read_discs(discs)))
    jobs = [j for f in sort.sort_all(args.bio2, args.only.upper()) for j in f.jobs if not j.built and (args.all or j.unplayed)]
    wanted: Dict[str, Set[tuple]] = defaultdict(set)
    for j in jobs:
        wanted[j.group] |= set(where(reach, j))
    reach.find(wanted)
    found = [judge(reach, j) for j in jobs]
    found.sort(key=lambda v: ((*TIERS, NEVER).index(v.tier), -len(v.rooms), v.job.group, v.job.root))
    print("\n".join(show(v) for v in found))
    print(f"{len(found)} behaviours: " + ", ".join(f"{sum(v.tier == t for v in found)} {t}" for t in (*TIERS, NEVER)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
