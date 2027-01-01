#!/usr/bin/env python3
"""Settings a player can choose that nothing reads (PLAN item 36).

RE2's MONAURAL was stored, saved and shown on the option page, and no sound ever played in mono: the audit had the
option page's routines as done, so it never asked what each choice changes. This lists every field of a struct of
ours named ...Settings that no code reads outside the files that keep it (the header and its .c, where the page
stores and saves it) and the tests.

The ones left on purpose are in settings_known.txt, with why (Controls TYPE A/B/C waits on a playtest): it only
gets shorter, and `refresh.sh check` fails on a new one.

    python3 plugin/tools/audit/re_play_settings.py
"""
from __future__ import annotations

import re
import sys
from pathlib import Path
from typing import Dict, List, Set

from re_play_chunks import PLUGIN, blank, our_sources, read

HERE = Path(__file__).resolve().parent
KNOWN = HERE / "settings_known.txt"
STRUCT = re.compile(r"typedef\s+struct\s+(\w*Settings)\s*\{(.*?)\}\s*\1\s*;", re.S)
FIELD = re.compile(r"([A-Za-z_]\w*)\s*(?:\[[^\]]*\])?\s*(?=[,;])")


def settings(sources: List[Path]) -> Dict[str, List[str]]:
    """Each ...Settings struct by its header's stem and name: its fields."""
    out: Dict[str, List[str]] = {}
    for path in sources:
        if path.suffix == ".h":
            for name, body in STRUCT.findall(blank(read(path))):
                fields = []
                for decl in body.split(";"):
                    decl = decl.strip()
                    if decl:
                        words = re.sub(r"^[\w\s*]*?\b(?:u?int\d+_t|int|unsigned|char|short|long|float|double|bool)\b",
                                       "", decl)
                        fields += [f for f in FIELD.findall(words + ";")]
                out[f"{path.stem}:{name}"] = fields
    return out


def unread(sources: List[Path]) -> List[str]:
    """stem:Struct.field for each setting nothing outside its own files reads."""
    found = settings(sources)
    text = {p: blank(read(p)) for p in sources}
    out = []
    for key, fields in found.items():
        stem, name = key.split(":")
        elsewhere = [t for p, t in text.items() if p.stem != stem]
        for f in fields:
            use = re.compile(r"(?:\.|->)\s*" + re.escape(f) + r"\b")
            if not any(use.search(t) for t in elsewhere):
                out.append(f"{name}.{f}")
    return sorted(out)


def known(path: Path = KNOWN) -> Set[str]:
    lines = path.read_text(encoding="utf-8").splitlines() if path.is_file() else []
    return {line.split("\t")[0].strip() for line in lines if line.strip() and not line.startswith("#")}


def main() -> int:
    now = unread(our_sources(PLUGIN))
    left = known()
    new, gone = sorted(set(now) - left), sorted(left - set(now))
    for s in now:
        print(("  " if s in left else "NEW ") + s)
    for s in gone:
        print(f"now read, take it out of settings_known.txt: {s}")
    return 1 if new or gone else 0


if __name__ == "__main__":
    sys.exit(main())
