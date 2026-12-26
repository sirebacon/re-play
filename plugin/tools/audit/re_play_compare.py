#!/usr/bin/env python3
"""One RE2 routine beside our code for it: its body, what it calls, the tables it reads, and every piece of ours that
names it, with the numbers that are in one and not the other.

    plugin/tools/audit/refresh.sh compare EM10:Em10_Damage

A number missing from ours is a place to look, not a fault: frames, shifts and work fields often have no twin here.
"""
from __future__ import annotations

import re
from pathlib import Path
from typing import Dict, List, NamedTuple, Optional, Set, Tuple

from re_play_chunks import Chunk, PLUGIN, TOKEN, blank, chunks, our_sources, read

NUMBER = re.compile(r"(?<![\w.])(0[xX][0-9a-fA-F]+|\d+)(?:[uUlL]*)(?![\w.])")
SMALL = 4                     # 0 to 4 are flags and steps everywhere: no use to compare


class Piece(NamedTuple):
    file: str
    chunk: Chunk


def bio2_index(bio2: Path, only_files: Optional[Set[str]] = None) -> Dict[str, List[Piece]]:
    index: Dict[str, List[Piece]] = {}
    for path in sorted(p for p in bio2.iterdir() if p.suffix.upper() == ".C"):
        if only_files is not None and path.name not in only_files:
            continue
        for c in chunks(read(path)):
            if c.name and (c.is_function or "=" in blank(c.text)):
                index.setdefault(c.name, []).append(Piece(path.name, c))
    return index


def pick(pieces: List[Piece], home: str, stem: str) -> Piece:
    """Statics share names between files: the routine's own file first, then its enemy's others."""
    return min(pieces, key=lambda p: (p.file != home, not p.file.startswith(stem)))


def numbers(text: str) -> Set[int]:
    return {n for n in (int(m, 16 if m[:2].lower() == "0x" else 10) for m in NUMBER.findall(blank(text))) if n > SMALL}


def show(piece_file: str, c: Chunk, limit: int, mark: str = "") -> List[str]:
    rows = c.text.split("\n")
    lo = 0
    if len(rows) > limit and mark:      # keep the lines around the first mention
        at = next((i for i, r in enumerate(rows) if re.search(r"\b" + re.escape(mark) + r"\b", r, re.I)), 0)
        lo = max(0, min(at - limit // 3, len(rows) - limit))
    out = [f"{c.line + i:5d}: {rows[i]}" for i in range(lo, min(len(rows), lo + limit))]
    if len(rows) > limit:
        out.append(f"       ... {piece_file}:{c.line}-{c.end_line}, {len(rows) - limit} more lines")
    return out


def compare(target: str, bio2: Path, group_files: List[str], status: str = "", note: str = "",
            root: Path = PLUGIN, limit: int = 160) -> str:
    routine = target.split(":", 1)[-1]
    index = bio2_index(bio2)
    names = {n.lower(): n for n, ps in index.items() if any(p.file in group_files and p.chunk.is_function for p in ps)}
    if routine.lower() not in names:
        near = sorted(n for low, n in names.items() if routine.lower() in low)
        raise ValueError(f"No routine '{routine}' in {', '.join(group_files)}."
                         + (f" Did you mean: {', '.join(near[:20])}" if near else ""))
    routine = names[routine.lower()]
    own = next(p for p in index[routine] if p.file in group_files and p.chunk.is_function)
    stem = own.file.split(".")[0].split("_S")[0]
    out = [f"# {target}: RE2 beside ours", ""]
    if status:
        out += [f"Ledger: **{status}** {note}", ""]
    out += [f"## RE2: {own.file}:{own.chunk.code_line}", "```c", *show(own.file, own.chunk, limit), "```"]

    used = [n for n in dict.fromkeys(TOKEN.findall(blank(own.chunk.text))) if n != routine and n in index]
    calls = [pick(index[n], own.file, stem) for n in used]
    tables = [p for p in calls if not p.chunk.is_function]
    calls = [p for p in calls if p.chunk.is_function]
    if tables:
        out += ["", "## Tables it reads", "```c"]
        for p in tables:
            out += [f"// {p.file}", *show(p.file, p.chunk, 24)]
        out += ["```"]
    if calls:
        out += ["", "## What it calls (short ones of this enemy or subsystem in full)"]
        room = limit
        for p in calls:
            size = p.chunk.end_line - p.chunk.line + 1
            near_by = p.file in group_files and size <= 30 and size <= room
            out.append(f"- `{p.chunk.name}` {p.file}:{p.chunk.code_line} ({size} lines)")
            if near_by:
                room -= size
                out += ["```c", *show(p.file, p.chunk, 30), "```"]
    users = []
    for name, pieces in index.items():
        for p in pieces:
            if name != routine and p.file in group_files and routine in TOKEN.findall(blank(p.chunk.text)):
                users.append(f"`{name}` {p.file}:{p.chunk.code_line}")
    if users:
        out += ["", "Reached from: " + ", ".join(users[:12]) + (f" and {len(users) - 12} more" if len(users) > 12 else "")]

    word = re.compile(r"\b" + re.escape(routine) + r"\b", re.I)
    ours, loose, left = [], [], limit * 2
    rules: Dict[str, Piece] = {}          # what our pieces lean on: the rules and tables the numbers sit in
    for path in our_sources(root):
        text = read(path)
        rel = path.relative_to(root).as_posix()
        if rel.startswith("enemy/") or "_re2." in rel:
            rules.update((c.name, Piece(rel, c)) for c in chunks(text) if "{" in blank(c.text) and c.name)
        if not word.search(text):
            continue
        hits = [c for c in chunks(text) if word.search(c.text)]
        ours += [Piece(rel, c) for c in hits]
        inside = {n for c in hits for n in range(c.line, c.end_line + 1)}
        loose += [f"{rel}:{i}" for i, row in enumerate(text.split("\n"), 1) if word.search(row) and i not in inside]
    out += ["", f"## Ours: {len(ours)} piece{'' if len(ours) == 1 else 's'} naming it"]
    ours.sort(key=lambda p: (p.file.endswith(".h"), not p.chunk.is_function))
    for p in ours:
        if left <= 0:
            out.append(f"- `{p.chunk.name}` {p.file}:{p.chunk.code_line}")
            continue
        body = show(p.file, p.chunk, min(80, left), routine)
        left -= len(body)
        out += ["", f"`{p.chunk.name}` {p.file}:{p.chunk.code_line}", "```c", *body, "```"]
    named = {p.chunk.name for p in ours if "{" in blank(p.chunk.text)}
    leaned = dict.fromkeys(t for p in ours for t in TOKEN.findall(blank(p.chunk.text)))
    helpers = [rules[t] for t in leaned if t in rules and t not in named]
    if helpers:
        out += ["", "### What those use of our RE2 rules"]
        for p in helpers:
            body = show(p.file, p.chunk, 40) if left > 0 else []
            left -= len(body)
            out += [f"`{p.chunk.name}` {p.file}:{p.chunk.code_line}", *(["```c", *body, "```"] if body else [])]
    if loose:
        out.append("Also named, outside any one function: " + ", ".join(loose[:10]))
    if not ours and not loose:
        out.append("Nothing names it: either it isn't built, or the code for it lacks its comment.")
    tests = [p.name for p in sorted((root / "tests").glob("*.c")) if word.search(read(p))] if (root / "tests").is_dir() else []
    if tests:
        out.append("Tests naming it: " + ", ".join(tests))
    if ours:
        theirs = numbers(own.chunk.text).union(*(numbers(p.chunk.text) for p in tables))
        mine = set().union(*(numbers(p.chunk.text) for p in ours + helpers))
        fmt = lambda s: ", ".join(f"{n} (0x{n:X})" if n > 9 else str(n) for n in sorted(s)) or "none"
        out += ["", "## Numbers", f"- In RE2's, not in ours: {fmt(theirs - mine)}",
                f"- In ours, not in RE2's: {fmt(mine - theirs)}"]
    return "\n".join(out) + "\n"


def audit_numbers(group_id: str, group_files: List[str], routine_names: List[str], bio2: Path,
                  root: Path = PLUGIN) -> str:
    """Batch-scan all cited routines in a group and list only those with constants in our code not in RE2's."""
    index = bio2_index(bio2, only_files=set(group_files))
    source_chunks: List[Tuple[str, str, List[Chunk]]] = []
    rules: Dict[str, Piece] = {}
    for path in our_sources(root):
        text = read(path)
        rel = path.relative_to(root).as_posix()
        cs = chunks(text)
        source_chunks.append((rel, text, cs))
        if rel.startswith("enemy/") or "_re2." in rel:
            rules.update((c.name, Piece(rel, c)) for c in cs if "{" in blank(c.text) and c.name)

    rows: List[Tuple[int, str, str, List[int]]] = []
    checked = 0
    for rname in routine_names:
        own = next((p for p in index.get(rname, []) if p.file in group_files and p.chunk.is_function), None)
        if not own:
            continue
        word = re.compile(r"\b" + re.escape(rname) + r"\b", re.I)
        ours: List[Piece] = []
        for rel, text, cs in source_chunks:
            if word.search(text):
                ours.extend(Piece(rel, c) for c in cs if word.search(c.text))
        if not ours:
            continue
        checked += 1
        stem = own.file.split(".")[0].split("_S")[0]
        used = [n for n in dict.fromkeys(TOKEN.findall(blank(own.chunk.text))) if n != rname and n in index]
        tables = [p for p in (pick(index[n], own.file, stem) for n in used) if not p.chunk.is_function]
        named = {p.chunk.name for p in ours if "{" in blank(p.chunk.text)}
        leaned = dict.fromkeys(t for p in ours for t in TOKEN.findall(blank(p.chunk.text)))
        helpers = [rules[t] for t in leaned if t in rules and t not in named]
        theirs = numbers(own.chunk.text).union(*(numbers(p.chunk.text) for p in tables))
        mine = set().union(*(numbers(p.chunk.text) for p in ours + helpers))
        extra = sorted(mine - theirs)
        if extra:
            rows.append((len(extra), rname, own.file, extra))

    rows.sort(key=lambda x: (-x[0], x[1]))
    out = [f"=== NUMBER DRIFT AUDIT: {group_id} ({len(rows)}/{checked} cited routines have extra constants) ==="]
    for count, rname, fname, extra in rows:
        preview = ", ".join(f"{n}(0x{n:X})" if n > 9 else str(n) for n in extra[:8])
        if len(extra) > 8:
            preview += f" (+{len(extra) - 8} more)"
        out.append(f"  {group_id}:{rname:<26} ({fname:<12}) [{count:>2} extra]  {preview}")
    if not rows:
        out.append("  (none — all cited routines' constants match RE2)")
    else:
        out.append(f"Inspect any row: plugin/tools/audit/refresh.sh compare {group_id}:{rows[0][1]}")
    return "\n".join(out)
