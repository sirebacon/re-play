#!/usr/bin/env python3
"""Ledger rows that say a routine is built (done, covered), with nothing that shows it.

A row has proof when a test does: the tests or DISC_CHECKS.md name the routine, or they call a function of ours that
names it (its comment or its body) or that the row's note names. Or its note says who saw it: "seen: <room, what>".
The rows without any when this check came in are in proof_known.txt: it only gets shorter.

    python3 plugin/tools/audit/re_play_proof.py [--write]     (--write: only drops rows from the list)
"""
from __future__ import annotations

import re
import sys
from pathlib import Path
from typing import Dict, Iterable, List, Set, Tuple

from re_play_chunks import PLUGIN, TOKEN, chunks, our_sources, read

HERE = Path(__file__).resolve().parent
LEDGER, KNOWN = HERE / "re2_audit_status.tsv", HERE / "proof_known.txt"
BUILT = ("done", "covered")
SEEN = re.compile(r"\bseen: *\S")
HEAD = ("# Built routines nothing shows yet (re_play_proof.py), group:routine. Take a row out by testing it or by a\n"
        "# \"seen: <room, what>\" in its ledger note. Never add one.\n")


def tested(root: Path = PLUGIN) -> Set[str]:
    """Every name the tests and the disc checks use."""
    files = [p for ext in ("*.c", "*.h", "*.py") for p in (root / "tests").rglob(ext)]
    names = {n for p in files for n in TOKEN.findall(read(p))}
    checks = root / "docs" / "DISC_CHECKS.md"
    return names | (set(TOKEN.findall(read(checks))) if checks.is_file() else set())


def citers(root: Path = PLUGIN) -> Dict[str, Set[str]]:
    """The functions of ours that name each word, by the word in small letters."""
    found: Dict[str, Set[str]] = {}
    for path in our_sources(root):
        for c in chunks(read(path)):
            if c.is_function:
                for word in TOKEN.findall(c.text):
                    found.setdefault(word.lower(), set()).add(c.name)
    return found


def proven(routine: str, note: str, tests: Set[str], cites: Dict[str, Set[str]]) -> bool:
    if SEEN.search(note) or routine.lower() in {t.lower() for t in tests if len(t) == len(routine)}:
        return True
    named = {n for n in TOKEN.findall(note) if "_" in n}       # a plain word in a note isn't one of ours, whatever it matches
    return bool((cites.get(routine.lower(), set()) | named & set().union(*cites.values())) & tests)


def rows(ledger: Path = LEDGER) -> List[Tuple[str, str, str]]:
    out = []
    for line in ledger.read_text(encoding="utf-8").splitlines():
        cells = line.split("\t")
        if not line.startswith("#") and len(cells) >= 3 and cells[2].strip().lower() in BUILT:
            out.append((cells[0], cells[1], cells[3] if len(cells) > 3 else ""))
    return out


def unproven(built: Iterable[Tuple[str, str, str]], root: Path = PLUGIN) -> List[str]:
    tests, cites = tested(root), citers(root)
    return [f"{group}:{routine}" for group, routine, note in built if not proven(routine, note, tests, cites)]


def known(path: Path = KNOWN) -> Set[str]:
    lines = path.read_text(encoding="utf-8").splitlines() if path.is_file() else []
    return {line.strip() for line in lines if line.strip() and not line.startswith("#")}


def main() -> int:
    built = rows()
    bare, listed = unproven(built), known()
    if "--write" in sys.argv[1:]:
        keep = [r for r in bare if r in listed or not KNOWN.is_file()]
        KNOWN.write_text(HEAD + "".join(f"{r}\n" for r in sorted(keep)), encoding="utf-8")
        listed = set(keep)
    new, stale = [r for r in bare if r not in listed], sorted(listed - set(bare))
    for r in new:
        print(f"{r} is marked as built and nothing shows it: test it, or say \"seen: <room, what>\" in its note")
    for r in stale:
        print(f"{r} is in proof_known.txt and has proof now: take it out (--write)")
    print(f"proof: {len(built) - len(bare)} of {len(built)} built routines have some, {len(bare)} have none ({len(new)} new)")
    return 1 if new or stale else 0


if __name__ == "__main__":
    sys.exit(main())
