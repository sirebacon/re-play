#!/usr/bin/env python3
"""Chances, shares and distances in our enemy code with no RE2 routine named beside them: perhaps made up.

    plugin/tools/audit/refresh.sh suspects            # by file, the likeliest first
    plugin/tools/audit/refresh.sh suspects damage     # files with that in their name

A list to check, never a test. One leaves it when the comment over the code, or in it, names the routine or table the
number comes from (`EM10.C Em10_Damage`; the file alone isn't enough, nor a routine the ledger calls invented), or when suspects_known.txt says why it isn't
RE2's to give. A real invention goes into the ledger: refresh.sh triage EM10:Em10_dm05 invented "why".
"""
from __future__ import annotations

import re
import sys
from pathlib import Path
from typing import Dict, List, NamedTuple, Set, Tuple

from re_play_chunks import PLUGIN, TOKEN, blank, chunks, read
from re_play_compare import bio2_index

LEDGER = Path(__file__).with_name("re2_audit_status.tsv")
LONG, NEAR = 40, 10          # in a piece longer than LONG lines, the name must be within NEAR lines above the number
KNOWN = Path(__file__).with_name("suspects_known.txt")
PLACES = ("enemy/*.c", "host-pe1/pe_re_enemy*.c")
KINDS: Tuple[Tuple[str, "re.Pattern[str]"], ...] = (
    ("chance", re.compile(r"\b(?:\w*rnd\w*|roll\w*)\s*(?:\([^()]*\))?\s*(?:%\s*\d+u?\s*\)?\s*)?[<>]=?\s*[\d.]+|\w*chance\w*\s*=\s*[1-9]")),
    ("share", re.compile(r"\w*_pct\s*(?:=|[<>]=?)\s*(?!100\b)[1-9]\d*|[*/]\s*0?\.\d+")),
    ("distance", re.compile(r"[<>]=?\s*(?!3276[78])\d{4,5}(?:\.0*)?\b(?!\s*[*/])")),
)


class Suspect(NamedTuple):
    path: str
    name: str
    line: int
    kind: str
    row: str


def known(path: Path = KNOWN) -> Set[Tuple[str, str]]:
    rows = path.read_text(encoding="utf-8").splitlines() if path.is_file() else []
    return {tuple(r.split("\t")[:2]) for r in rows if r.strip() and not r.startswith("#")}  # type: ignore[misc]


def invented(path: Path = LEDGER) -> Set[str]:
    rows = [r.split("\t") for r in path.read_text(encoding="utf-8").splitlines() if not r.startswith("#")]
    return {r[1].strip().lower() for r in rows if len(r) > 2 and r[2].strip() == "invented"}


def suspects(routines: Set[str], root: Path = PLUGIN, skip: Set[Tuple[str, str]] = frozenset()) -> List[Suspect]:
    low = {r.lower() for r in routines}
    found = []
    for path in sorted(p for g in PLACES for p in root.glob(g)):
        rel = path.relative_to(root).as_posix()
        for c in chunks(read(path)):
            if (rel, c.name) in skip or "{" not in c.text:
                continue
            rows, code = c.text.split("\n"), blank(c.text)
            said = "".join(a if b != a else "\n" if a == "\n" else " " for a, b in zip(c.text, code)).split("\n")
            names = [bool(low & {t.lower() for t in TOKEN.findall(row)}) for row in said]   # in comments, not code
            if any(names) and len(rows) <= LONG:
                continue
            for i, row in enumerate(code.split("\n")):
                kind = next((k for k, pattern in KINDS if pattern.search(row)), None)
                if kind and not any(names[max(0, i - NEAR):i + 1]):
                    found.append(Suspect(rel, c.name, c.line + i, kind, rows[i].strip()))
    return found


def report(found: List[Suspect], only: str = "") -> str:
    by: Dict[Tuple[str, str], List[Suspect]] = {}
    for s in found:
        if only.lower() in s.path.lower():
            by.setdefault((s.path, s.name), []).append(s)
    weight = {"chance": 3, "share": 3, "distance": 1}
    out = [f"{sum(map(len, by.values()))} numbers in {len(by)} places with no RE2 routine named beside them"]
    for (path, name), rows in sorted(by.items(), key=lambda e: (-sum(weight[s.kind] for s in e[1]), e[0])):
        out.append(f"\n{path}:{rows[0].line} {name}")
        out += [f"  {s.line:5d} {s.kind:<8} {s.row[:120]}" for s in rows[:6]]
        if len(rows) > 6:
            out.append(f"        ... {len(rows) - 6} more")
    return "\n".join(out)


def main() -> int:
    names = {n for n in bio2_index(Path(sys.argv[1])) if len(n) > 5 and "_" in n}
    names = {n for n in names if n.lower() not in invented()}
    print(report(suspects(names, skip=known()), sys.argv[2] if len(sys.argv) > 2 else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())
