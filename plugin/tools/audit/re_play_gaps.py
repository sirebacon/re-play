#!/usr/bin/env python3
"""The ways a routine of RE2's looked covered when it wasn't, each as a list the audit can print and check.

Plan items 25 to 34 were all routines the audit had called covered. Reading why (PLAN item 36) gave these kinds:

- **Under a built caller.** Ours does a routine, and RE2's body of it calls one that nobody has looked at, or one
  called `na` for a reason that doesn't answer for that caller. The stairs of item 27 were `na` ("Aya walks stairs
  herself") under the scripted walk; the crow's and the licker's shadows of item 29 sat inside enemy routines we
  have. A callee leaves this list by a ledger row of its own; an `na` row by a note that names the caller.
- **Named only in a comment.** Outside the fights a comment that names a routine made it covered with no row at
  all. Item 26's stand-still mode was named in a comment on the idle clip; the damage zones were named on code that
  only took life. Each needs a note of its own, as the 256 rows of item 24 got.
- **Known and not planned.** A `todo` row is a gap, and a gap is built from PLAN.md: item 25 sat `todo` a day with
  no plan item. Its note says which (`PLAN 25`).

The routines on the first two lists when this came in are in calls_known.txt and named_known.txt; those lists only
get shorter, and `refresh.sh check` fails on a new one.
"""
from __future__ import annotations

import re
from pathlib import Path
from typing import TYPE_CHECKING, Dict, List, Set, Tuple

from re_play_chunks import blank

if TYPE_CHECKING:
    from re_play_bio2_audit import GroupSummary, RoutineInfo

HERE = Path(__file__).resolve().parent
CALLS_KNOWN = HERE / "calls_known.txt"
NAMED_KNOWN = HERE / "named_known.txt"
CALLS_HEAD = ("# Routines RE2 calls from one we have, with no row of their own, or na for a reason that doesn't name that\n"
              "# caller (re_play_gaps.py, refresh.sh outside), group:routine. Take one out by reading it beside the caller\n"
              "# and giving it a row (done, covered, todo with its PLAN item, or na naming the caller). Never add one.\n")
NAMED_HEAD = ("# Routines outside the fights that only a comment of ours names, with no ledger row (re_play_gaps.py,\n"
              "# refresh.sh outside), group:routine. Take one out by reading it against ours and giving it a row. Never add one.\n")
PLAN_REF = re.compile(r"\bPLAN\s+(\d+)\b|\bplan item\s+(\d+)\b", re.I)
WORD = re.compile(r"\b([A-Za-z_]\w*)\b")      # a call, or a routine handed on by name (pTbefore_func = Shadow_move)
DECL = re.compile(r"^(?:register\s+)?(?:const\s+|unsigned\s+|signed\s+|struct\s+)*\w+[\s*]+\w+(?:\[[^\]]*\])?$")


def real(body: str) -> bool:
    """More to it than handing on: two steps at least (declarations aren't steps)."""
    body = blank(body)
    said = [s.strip(" {}\n\t") for s in body.strip()[1:-1].split(";")] if body.strip() else []
    said = [s for s in said if s and s != "return" and not DECL.match(s)]
    return len(said) > 1


class Web:
    """Who calls whom in RE2, by routine. Statics share names between files, so a name goes to its own file's routine
    first, then to its own group's (EM22.C hands on EM22_SUB.C's Shadow_move), then to the only one of that name."""

    def __init__(self, bio2: Path, groups: "List[GroupSummary]", bodies: Dict[Tuple[str, str], str]):
        self.bodies = bodies
        self.in_file: Dict[str, Dict[str, "RoutineInfo"]] = {}
        self.by_name: Dict[str, List["RoutineInfo"]] = {}
        for g in groups:
            for r in g.routines:
                self.in_file.setdefault(r.file_name, {})[r.name] = r
                self.by_name.setdefault(r.name, []).append(r)

    def calls(self, r: "RoutineInfo") -> List["RoutineInfo"]:
        out = []
        for w in dict.fromkeys(WORD.findall(blank(self.bodies.get((r.file_name, r.name), "")))):
            if w == r.name:
                continue
            c = self.in_file.get(r.file_name, {}).get(w)
            same = [o for o in self.by_name.get(w, []) if o.group_id == r.group_id]
            if c is None and len(same) == 1:
                c = same[0]
            if c is None and len(self.by_name.get(w, [])) == 1:
                c = self.by_name[w][0]
            if c is not None:
                out.append(c)
        return out

    def is_real(self, r: "RoutineInfo") -> bool:
        return real(self.bodies.get((r.file_name, r.name), ""))


def built(r: "RoutineInfo") -> bool:
    """Ours is said to do it: a row that says so, or a name in our code or its comments with no row."""
    return r.ledger_status in ("done", "covered") or (not r.ledger_status and r.cited and not r.is_boilerplate)


def unanswered(caller: "RoutineInfo", callee: "RoutineInfo", web: Web) -> bool:
    if callee.is_boilerplate or callee.ledger_status in ("todo", "invented", "done", "covered", "psx-only", "bonus-mode"):
        return False
    if callee.ledger_status == "na":
        return not re.search(r"\b" + re.escape(caller.name) + r"\b", callee.ledger_note, re.I)
    return not callee.cited and web.is_real(callee)        # nobody has named it or looked at it


def under_built(groups: "List[GroupSummary]", web: Web) -> List[Tuple["RoutineInfo", "RoutineInfo"]]:
    """Each routine RE2 calls from one ours does, that has no row of its own (or an na that doesn't name the caller)."""
    pairs = []
    for g in groups:
        for r in g.routines:
            if built(r):
                pairs += [(r, c) for c in web.calls(r) if unanswered(r, c, web)]
    return pairs


def named_only(subsystems: "List[GroupSummary]", code_names: Set[str]) -> List["RoutineInfo"]:
    """Outside the fights: no row, and only a comment names it (no code of ours carries its name)."""
    return [r for s in subsystems for r in s.routines
            if not r.ledger_status and r.cited and not r.is_boilerplate and r.name.lower() not in code_names]


def unplanned(groups: "List[GroupSummary]", plan: str) -> List["RoutineInfo"]:
    """todo rows whose note names no plan item, or one PLAN.md doesn't have."""
    items = set(re.findall(r"(?m)^\|\s*(\d+)\s*\|", plan))
    out = []
    for g in groups:
        for r in g.routines:
            if r.ledger_status == "todo":
                refs = {a or b for a, b in PLAN_REF.findall(r.ledger_note)}
                if not refs or not refs <= items:
                    out.append(r)
    return out


def key(r: "RoutineInfo") -> str:
    return f"{r.group_id}:{r.name}"


def known(path: Path) -> Set[str]:
    lines = path.read_text(encoding="utf-8").splitlines() if path.is_file() else []
    return {line.split("\t")[0].strip() for line in lines if line.strip() and not line.startswith("#")}


def write_known(path: Path, head: str, rows: List[str]) -> None:
    path.write_text(head + "".join(f"{r}\n" for r in sorted(set(rows))), encoding="utf-8")
