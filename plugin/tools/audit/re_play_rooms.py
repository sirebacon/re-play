#!/usr/bin/env python3
"""Every room, one after another, held against its own data: the report over pe-re-room-audit (re_play_room_audit.c).

    python3 plugin/tools/audit/re_play_rooms.py <store root> [--saves <folder of .resave files> ...]
            [--log <pe_mods.log> ...] [--room 1-01] [--md <report.md>]

Each room of the store is entered in a new game, by the door that leads in, and again from every checkpoint of it
given. --log adds what a game really drew: its log with PE_TEST_RE_SCENE=1 set names everyone drawn and
the clip they are in; one log can hold many rooms.
A room is "fine", "wrong", or "not checked" for each of the three ways. The report names rooms and enemies of the
player's own copy: it stays with them (build/ by default), not in the repository. Exit 1 when anything is wrong.
"""
from __future__ import annotations

import argparse
import os
import re
import subprocess
import sys
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from typing import Dict, List, NamedTuple, Set, Tuple

ROOT = Path(__file__).resolve().parents[3]
PLAYERS = {"0": "A", "1": "B"}                               # the store's two versions of each room (RE2: Leon, Claire)
CHUNK = 40                                                   # saves a run: a few seconds each


class Row(NamedTuple):
    room: str
    player: str
    source: str
    status: str
    kind: str
    text: str


def parse(out: str) -> List[Row]:
    rows = []
    for line in out.splitlines():
        cells = line.split("\t")
        if len(cells) == 6:
            rows.append(Row(*cells))
    return rows


def audit(tool: Path, store: Path, saves: List[Path], jobs: int) -> List[Row]:
    runs: List[List[str]] = [[str(tool), str(store)]]
    runs += [[str(tool), str(store), *map(str, saves[i:i + CHUNK])] for i in range(0, len(saves), CHUNK)]

    def one(cmd: List[str]) -> List[Row]:
        done = subprocess.run(cmd, capture_output=True, text=True, errors="replace")
        if done.returncode not in (0, 1):                    # it fell over: that is a finding too
            last = done.stderr.strip().splitlines()[-1:] or [f"exit {done.returncode}"]
            return parse(done.stdout) + [Row("?", "0", cmd[2], "bad", "audit", f"the audit stopped: {last[0]}")]
        return parse(done.stdout)

    with ThreadPoolExecutor(jobs) as pool:
        return [row for rows in pool.map(one, runs) for row in rows]


def drawn(log: str, source: str) -> List[Row]:
    """What a game drew, by the room it was in: a clip that was not found is a wrong one."""
    rows: List[Row] = []
    room = player = ""
    seen: Set[str] = set()
    for line in log.splitlines():
        at = re.search(r"\bin room ([1-7])-([0-9A-F]{2}), player (\d)", line)
        if at:
            room, player = f"{at.group(1)}-{at.group(2)}", at.group(3)
            rows.append(Row(room, player, source, "ok", "", "shown"))
            continue
        still = re.search(r"draws: (EM\w+) slot (\d+) in no clip$", line)
        if still and room:
            rows.append(Row(room, player, source, "note", "drawn", f"{still.group(1)} slot {still.group(2)} is drawn in no clip"))
            continue
        clip = re.search(r"clip: (EM\w+) slot (\d+) move (\d+) .* in (.+?)(, NOT FOUND.*)?$", line)
        if not clip or not room:
            continue
        key = f"{room} {player} {clip.group(1)} {clip.group(2)} {clip.group(3)} {clip.group(4)}"
        if key in seen:
            continue
        seen.add(key)
        bad = bool(clip.group(5))
        rows.append(Row(room, player, source, "bad" if bad else "ok", "drawn" if bad else "",
                        f"{clip.group(1)} slot {clip.group(2)} move {clip.group(3)} of {clip.group(4)}" +
                        (" is not found: the wrong list was played" if bad else "")))
    return rows


def state(rows: List[Row]) -> str:
    return "not checked" if not rows else "**wrong**" if any(r.status == "bad" for r in rows) else "fine"


def report(rows: List[Row], logs: List[Row]) -> str:
    by: Dict[Tuple[str, str], List[Row]] = defaultdict(list)
    for r in rows:
        by[(r.room, r.player)].append(r)
    draws: Dict[Tuple[str, str], List[Row]] = defaultdict(list)
    for r in logs:
        draws[(r.room, r.player)].append(r)
    keys = sorted(by)
    counts: Dict[str, int] = defaultdict(int)
    lines, found = [], defaultdict(set)
    for key in keys:
        data = [r for r in by[key] if r.source == "data"]
        saved = [r for r in by[key] if r.source != "data"]
        cells = [state(data), state(saved), state(draws[key])]
        n = len({r.source for r in saved})
        overall = "wrong" if "**wrong**" in cells else "fine" if "fine" in cells[1:] else "data only"
        counts[overall] += 1
        lines.append(f"| {key[0]} | {PLAYERS.get(key[1], key[1])} | {cells[0]} | {cells[1]}{f' ({n})' if n else ''} | {cells[2]} |")
        for r in by[key] + draws[key]:
            if r.status in ("bad", "note"):
                found[(r.status, r.room, r.kind, r.text)].add("data" if r.source == "data" else Path(r.source).stem)
    out = ["# Room report", "",
           f"{len(keys)} rooms: {counts['fine']} fine, {counts['wrong']} wrong, {counts['data only']} checked by their data only "
           "(no save of them, nothing drawn).", ""]
    for status, title in (("bad", "Wrong"), ("note", "To know")):
        out += [f"## {title}", ""]
        picked = [(k, v) for k, v in sorted(found.items()) if k[0] == status]
        out += [f"- **{k[1]}** {k[2]}: {k[3]} ({len(v)} {'way' if len(v) == 1 else 'ways'} in)" for k, v in picked] or ["Nothing."]
        out.append("")
    out += ["## Every room", "", "| Room | Version | New game | Saves | Drawn in the game |", "| --- | --- | --- | --- | --- |", *lines, ""]
    return "\n".join(out)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("store", type=Path)
    ap.add_argument("--saves", type=Path, nargs="*", default=[])
    ap.add_argument("--log", type=Path, nargs="*", default=[])
    ap.add_argument("--room", default="")
    ap.add_argument("--tool", type=Path, default=ROOT / "build/plugin/tests/pe-re-room-audit")
    ap.add_argument("--md", type=Path, default=ROOT / "build/room-report.md")
    ap.add_argument("--jobs", type=int, default=min(6, os.cpu_count() or 2))
    args = ap.parse_args()
    if not args.tool.is_file():
        sys.exit(f"{args.tool} is not built: cmake --build build/plugin --target pe-re-room-audit")
    want = args.room.upper()
    saves = [p for d in args.saves for p in ([d] if d.is_file() else sorted(d.glob("*.resave")))]
    if want:
        saves = [p for p in saves if p.stem.upper() == want]
    rows = audit(args.tool, args.store, saves, args.jobs)
    logs = [r for p in args.log for r in drawn(p.read_text(encoding="utf-8", errors="replace"), str(p))]
    if want:
        rows, logs = [r for r in rows if r.room == want], [r for r in logs if r.room == want]
    if not rows:
        sys.exit(f"no rooms found in {args.store}")
    text = report(rows, logs)
    args.md.parent.mkdir(parents=True, exist_ok=True)
    args.md.write_text(text, encoding="utf-8")
    print(text.split("## Every room")[0].rstrip())
    print(f"\nWrote {args.md}")
    return 1 if any(r.status == "bad" for r in rows + logs) else 0


if __name__ == "__main__":
    sys.exit(main())
