#!/usr/bin/env python3
"""Sorts the enemy routines nothing of ours names, so what's left to read is the behaviours and not 1,100 names.

Each open routine is empty, small (it only hands on to another, or nothing runs it), or real; a real one that is a step
or a helper of a single routine is put under it. What's left is one job per behaviour, those with a move ours never
plays (re_play_moves.py) first.

    plugin/tools/audit/refresh.sh sort [EM10]
"""
from __future__ import annotations

import re
import sys
from collections import Counter
from pathlib import Path
from typing import Dict, List, NamedTuple, Set

import re_play_bio2_audit as audit
import re_play_moves as moves
from re_play_chunks import Chunk, PLUGIN, TOKEN, blank

EMPTY, SMALL, REAL = "empty", "small", "real"
STEP = re.compile(r"\bRoutine_[23]\b|\bTimer|\bStatus\b")
FIGHT = {"damage": 0, "death": 1, "attack": 2, "hold": 2, "move/ai": 3, "helper": 4, "scene": 5}


class Job(NamedTuple):
    group: str
    root: str
    category: str
    built: bool                      # the routine at its head is already ours: these are parts of it
    parts: List[str]                 # the open routines under it, itself first when it's open
    unplayed: List[moves.Move]


class Sorted(NamedTuple):
    group: str
    size: Dict[str, str]             # each open routine: empty, small or real
    jobs: List[Job]


def body(c: Chunk) -> str:
    code = blank(c.text)
    return " ".join(code[code.index("{") + 1:code.rindex("}")].split()) if "{" in code else ""


def weigh(c: Chunk, used: bool) -> str:
    """How much there is to a routine: declarations aren't work."""
    said = [s.strip(" {}") for s in body(c).split(";")]
    said = [s for s in said if s and s != "return" and (re.search(r"[=(]|\+\+|--", s) and not re.match(r"register\s+\w+[\s*]+\w+$", s))]
    if not said:
        return EMPTY
    return REAL if used and len(said) > 1 else SMALL


class Web(NamedTuple):
    """Who runs whom in one enemy's source."""
    pieces: Dict[str, Chunk]
    users: Dict[str, Set[str]]       # a routine or a table -> the routines and tables that name it
    acts: Set[str]                   # behaviours: what a Routine_0 or Routine_1 table picks


def web(files: Dict[str, List[Chunk]]) -> Web:
    pieces: Dict[str, Chunk] = {}
    for cs in files.values():
        for c in cs:
            code = blank(c.text)
            if c.name and "{" in code and (c.is_function or "=" in code):
                if c.name not in pieces or len(c.text) > len(pieces[c.name].text):
                    pieces[c.name] = c
    users: Dict[str, Set[str]] = {n: set() for n in pieces}
    acts: Set[str] = set()
    for name, c in pieces.items():
        code = blank(c.text)
        for word in set(TOKEN.findall(code)):
            if word in pieces and word != name:
                users[word].add(name)
        if c.is_function:
            for m in re.finditer(r"\b(\w+)\s*\[([^;]*?)\]\s*\(", code):
                table = pieces.get(m.group(1))
                if table and not table.is_function and re.search(r"\bRoutine_[01]\b", m.group(2)) and not STEP.search(m.group(2)):
                    acts |= {w for w in TOKEN.findall(blank(table.text)) if w in pieces and pieces[w].is_function}
    return Web(pieces, users, acts)


def head_of(name: str, w: Web) -> str:
    """The behaviour a routine is a step or a helper of: itself unless only one other runs it."""
    seen = {name}
    while True:
        pair = re.sub(r"_br\b|_br(?=_)", "", name), re.sub(r"_br_", "_mv_", name)       # the check that picks a move, by the move
        by = {p for p in pair if p != name and p in w.pieces}
        if not by:
            if name in w.acts:
                break
            by = {u for x in w.users.get(name, ()) for u in ([x] if w.pieces[x].is_function else w.users[x])
                  if w.pieces[u].is_function} - {name}
        if len(by) != 1 or by & seen:
            break
        name = by.pop()
        seen.add(name)
    return name


def sort_group(bio2: Path, g: "audit.GroupSummary", unplayed: Dict[moves.Move, List[str]]) -> Sorted:
    w = web(moves.source(bio2, g.group_id))
    known = {r.name: r for r in g.routines}
    size, under = {}, {}
    for r in g.routines:
        if r.resolved or r.is_boilerplate or r.name not in w.pieces:
            continue
        size[r.name] = weigh(w.pieces[r.name], bool(w.users[r.name]))
        if size[r.name] == REAL:
            head = head_of(r.name, w)
            under.setdefault(head if head in known else r.name, []).append(r.name)
    jobs = []
    for head, parts in under.items():
        parts.sort(key=lambda n: (n != head, n))
        names = set(parts) | {head}
        jobs.append(Job(g.group_id, head, known[head].category, known[head].resolved, parts,
                        [m for m, who in unplayed.items() if names & set(who)]))
    jobs.sort(key=lambda j: (j.built, not j.unplayed, FIGHT.get(j.category, 4), j.root))
    return Sorted(g.group_id, size, jobs)


def enemies(bio2: Path, root: Path = PLUGIN.parent) -> List["audit.GroupSummary"]:
    named, files = audit.scan_replay_citations(root)
    found = audit.run_enemy_audit(bio2, named, files)
    audit.apply_ledger(found, audit.load_ledger(Path(audit.__file__).with_name("re2_audit_status.tsv")))
    return [g for g in found if g.group_id not in audit.NPC_IDS]


def sort_all(bio2: Path, only: str = "") -> List[Sorted]:
    unplayed = {r.group: r.missing for r in moves.reports(bio2)}
    return [sort_group(bio2, g, unplayed.get(g.group_id, {})) for g in enemies(bio2) if not only or g.group_id == only]


def headline(found: List[Sorted]) -> List[str]:
    size = Counter(s for f in found for s in f.size.values())
    jobs = [j for f in found for j in f.jobs]
    new = [j for j in jobs if not j.built]
    return [f"{sum(size.values())} enemy routines nothing of ours names: {size[EMPTY]} empty, {size[SMALL]} that only hand on "
            f"or never run, {size[REAL]} real.",
            f"The real ones are {len(jobs)} jobs: {len(jobs) - len(new)} are parts of behaviours we have, {len(new)} are "
            f"behaviours of their own, {sum(1 for j in new if j.unplayed)} of those with a move ours never plays."]


def line(j: Job) -> str:
    more = f" +{len(j.parts) - 1}" if len(j.parts) > 1 else ""
    clip = "  never played: " + ", ".join(f"{b}:{n}" for b, n in j.unplayed) if j.unplayed else ""
    return f"  {j.group}:{j.root}{more}  ({j.category}){clip}"


def main() -> int:
    bio2, only = Path(sys.argv[1]), sys.argv[2].upper() if len(sys.argv) > 2 else ""
    found = sort_all(bio2, only)
    print("\n".join(headline(found)))
    for f in found:
        size, new = Counter(f.size.values()), [j for j in f.jobs if not j.built]
        print(f"{f.group}: {len(new)} behaviours, {len(f.jobs) - len(new)} with parts to check, {size[EMPTY]} empty, {size[SMALL]} small")
        if only:
            print("\n".join(line(j) for j in new))
            print(" parts of ones we have:")
            print("\n".join(line(j) for j in f.jobs if j.built))
    print("One of them: plugin/tools/audit/refresh.sh hook <group:routine>")
    return 0


if __name__ == "__main__":
    sys.exit(main())
