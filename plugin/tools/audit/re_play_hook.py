#!/usr/bin/env python3
"""Everything it takes to hook up one enemy behaviour of RE2's, on a page: what sets it off, what it does step by step
(moves, sounds, damage, speeds, waits), where the ones beside it live in our code, and the edits to make.

    plugin/tools/audit/refresh.sh hook EM10:Em10_mv0d                 the page
    plugin/tools/audit/refresh.sh hook EM10:Em10_mv0d --start rush    also makes the start: its clips in battle_clips, a
                                                                      rule file and a test that pass, the ledger row
What --start makes only plays the moves in order. The numbers on the page still have to go in, and re-unwired fails
until something in host-pe1/ calls the rule.
"""
from __future__ import annotations

import re
import sys
from pathlib import Path
from typing import Dict, List, NamedTuple, Optional, Tuple

import re_play_bio2_audit as audit
import re_play_moves as moves
import re_play_sort as sort
from re_play_chunks import PLUGIN, TOKEN, blank, chunks, our_sources, read

WEAPONS = {1: "knife", 2: "handgun", 3: "handgun", 4: "handgun", 5: "magnum", 6: "custom magnum", 7: "shotgun",
           8: "custom shotgun", 9: "grenade", 10: "fire rounds", 11: "acid rounds", 12: "bowgun", 14: "spark shot",
           15: "machine gun", 16: "flamethrower", 17: "rocket", 18: "gatling gun"}
FACTS = [("within or past", r"\bL_pl\s*([<>]=?\s*\w+)"), ("on its frame", r"\bMove_cnt\s*([=<>]=?\s*\w+)"), ("a hold", r"\bGacha_ch\s*\(([^;]*)\)"),
         ("sound", r"\bSnd_se_\w+\s*\(\s*([^,;]+),"), ("takes life", r"\bPl_life_down\s*\(([^;]*)\)\s*;"),
         ("speed x", r"\bSpd_x\s*=(?!=)\s*([^;]+);"), ("speed y", r"\bSpd_y\s*=(?!=)\s*([^;]+);"), ("speed z", r"\bSpd_z\s*=(?!=)\s*([^;]+);"),
         ("falls faster by", r"\bAcc_y\s*=(?!=)\s*([^;]+);"), ("waits", r"\bTimer\d?\s*=(?!=)\s*([^;]+);"),
         ("turns", r"\bGoto00\s*\(([^;]*)\)\s*;"), ("effect", r"\bEsp_call\w*\s*\(\s*([^,;]+),"), ("shakes the pad", r"\bPad_vib\w*\s*\(([^;]*)\)\s*;"),
         ("goes to", r"\bRoutine_[01]\s*=(?!=)\s*([^;]+);")]


class Step(NamedTuple):
    name: str
    plays: List[moves.Move]
    does: List[str]


def facts(code: str) -> List[str]:
    out = []
    for what, pattern in FACTS:
        got = list(dict.fromkeys(" ".join(m.group(1).split()).replace("pEm, ", "").replace("pEm->", "") for m in re.finditer(pattern, code)))
        if got:
            out.append(f"{what} {', '.join(got[:4])}")
    return out


def cases(code: str) -> List[Tuple[str, str]]:
    """A routine's own steps: the cases of its switch on Routine_2, or all of it as one."""
    m = re.search(r"switch\s*\(\s*pEm->Routine_2\s*\)\s*\{", code)
    if not m:
        return [("", code)]
    end, depth, at = m.end(), 1, []
    while end < len(code) and depth:
        if depth == 1:
            label = re.compile(r"\bcase\s+(\w+)\s*:").match(code, end)
            if label and not re.match(r"\w", code[end - 1]):
                at.append((label.group(1), end))
        depth += (code[end] == "{") - (code[end] == "}")
        end += 1
    cuts = [a for _, a in at] + [end]
    return [(name, code[a:b]) for (name, a), b in zip(at, cuts[1:])]


def steps(names: List[str], w: sort.Web, played: Dict[str, List[moves.Move]]) -> List[Step]:
    """What it does, a step at a time. Moves go to the case that sets them when it says so plainly."""
    out = []
    for name in names:
        code = blank(w.pieces[name].text)
        parts = cases(code)
        left = list(played.get(name, []))
        for label, text in parts:
            here = [m for m in left if any(n == m[1] for n in set_here(text))] if len(parts) > 1 else left
            left = [m for m in left if m not in here]
            out.append(Step(f"{name} {label}".strip(), here, facts(text)))
        if left and len(parts) > 1:
            out.append(Step(f"{name} (one or the other)", left, []))
    return [s for s in out if s.plays or s.does]


def set_here(text: str) -> List[int]:
    found = []
    for m in moves.SET.finditer(text):
        v = moves.Expression(m.group(2) or m.group(4) or "", {}).value()
        found += [n & 0xFF for n in v] if v is not moves.ANY else []
    return found


def set_off(name: str, w: sort.Web) -> List[str]:
    """Which tables pick it, at which places: a damage table's row is the weapon."""
    out = []
    for user in sorted(w.users.get(name, ())):
        if w.pieces[user].is_function:
            out.append(f"{user} runs it")
            continue
        code = blank(w.pieces[user].text)
        rows = re.findall(r"\{([^{}]*)\}", code)
        at = [(i, [j for j, x in enumerate(r.split(",")) if re.search(rf"\b{name}\b", x)]) for i, r in enumerate(rows)] if len(rows) > 1 \
            else [(i, []) for i, x in enumerate(rows[0].split(",") if rows else []) if re.search(rf"\b{name}\b", x)]
        at = [(i, cols) for i, cols in at if cols or len(rows) == 1]
        by = next((m.group(1) for u in sorted(w.users[user]) for m in [re.search(rf"\b{user}\s*((?:\[[^;(]*?\])+)\s*\(", blank(w.pieces[u].text))] if m), "")
        if re.search(r"dm|die|dead", user, re.I) and "Routine_1" in by:
            up = 1 if re.search(r"Routine_1\s*-\s*1", by) else 0
            said = [f"weapon {i + up} ({WEAPONS.get(i + up, '?')})" + (f" at {'/'.join(map(str, c))}" if c else "") for i, c in at]
        else:
            said = [str(i) + (f" at {'/'.join(map(str, c))}" if c else "") for i, c in at]
            who = sorted({x for i, _ in at for x in sent_to(i, w) if x != name}) if "Routine_1" in by else []
            if who:
                said[-1] += "; sent there by " + ", ".join(who[:6])
        out.append(f"{user}{by}: {', '.join(said)}")
    return out


def sent_to(act: int, w: sort.Web) -> List[str]:
    """The routines that turn an enemy to its behaviour `act`: Routine_1, or Routine_0 and it in one write."""
    out = []
    for n, c in w.pieces.items():
        for m in re.finditer(r"\bpEm->Routine_([01])\s*=(?!=)\s*(0[xX][0-9a-fA-F]+|\d+)\s*;", blank(c.text) if c.is_function else ""):
            v = int(m.group(2), 0)
            if v == act if m.group(1) == "1" else v & 0xFF == 1 and v >> 8 & 0xFF == act and v > 0xFF:
                out.append(n)
    return out


def beside(name: str, w: sort.Web, cited: Dict[str, "audit.RoutineInfo"], root: Path) -> List[str]:
    """Our functions for the routines the same tables pick: where this one goes too."""
    tables = [u for u in w.users.get(name, ()) if not w.pieces[u].is_function]
    near = {n for t in tables for n in TOKEN.findall(blank(w.pieces[t].text)) if n != name and n in cited and cited[n].cited} or \
        {n for n, r in cited.items() if r.cited and r.category == cited[name].category}      # else its enemy's others of a kind
    word = re.compile(r"\b(" + "|".join(map(re.escape, sorted(near))) + r")\b") if near else None
    found: Dict[Tuple[str, str, int], set] = {}
    for path in our_sources(root) if word else []:
        rel = path.relative_to(root).as_posix()
        if path.suffix != ".c" or not rel.startswith(("enemy/", "host-pe1/")):
            continue
        for c in chunks(read(path)):
            got = set(word.findall(c.text)) if c.is_function else set()
            if got:
                found[(rel, c.name, c.code_line)] = got
    best = sorted(found.items(), key=lambda kv: (-len(kv[1]), kv[0]))
    rules, hosts = [b for b in best if b[0][0].startswith("enemy/")], [b for b in best if b[0][0].startswith("host-pe1/")]
    return [f"{where} `{fn}` {rel}:{line} ({', '.join(sorted(got)[:3])})"
            for where, part in (("rule", rules[:4]), ("host", hosts[:5])) for (rel, fn, line), got in part]


# ---- the clips ----

def add_clip(text: str, group: str, move: moves.Move, name: str) -> Tuple[str, str]:
    """battle_clips with `move` in the group's packs: the new text and what was done."""
    bank, n = move
    kind = int(group[2:], 16)
    m = re.search(r"kind < 0x20\) return CLIPS\((\w+)\)", text) if group == "EM10" else \
        re.search(rf"case 0x{kind:02X}: return CLIPS\((\w+)\)", text, re.I)
    if n in {b[1] for b in moves.rule_clips(text).get(kind, set()) if b[0] == bank}:
        return text, f"{bank}:{n} is in already"
    said = "" if bank == "own" else f', "{bank}"'
    if not m:
        text = text.replace("    *n = 0;\n    if (kind >= 0x10", f'    static const PeReBattleClip k_{name}[] = {{{{"{name}", {n}{said}}}}};\n'
                            "    *n = 0;\n    if (kind >= 0x10", 1)
        return text.replace("    default: return NULL;\n    }\n}\n#undef CLIPS",
                            f"    case 0x{kind:02X}: return CLIPS(k_{name});\n    default: return NULL;\n    }}\n}}\n#undef CLIPS", 1), \
            f"a list of its own, k_{name}"
    row = re.search(rf"PeReBattleClip {m.group(1)}\[\]\s*=\s*\{{(.*?)\}};", text, re.S)
    joined = re.search(r'\{"\w+",\s*\w+,\s*' + ("NULL" if bank == "own" else f'"{bank}"') + r",\s*(\w+),", row.group(1))
    if joined:                                       # one clip that holds many: at its end, its places are found by this list
        at = re.search(rf"{joined.group(1)}\[\]\s*=\s*\{{[^}}]*", text).end()
        return text[:at] + f", {n}" + text[at:], f"at the end of {joined.group(1)}"
    names = set(re.findall(r'\{"(\w+)"', row.group(1)))
    name = next(x for x in [name] + [f"{name}_{i}" for i in range(2, 99)] if x not in names)
    return text[:row.end(1)] + f', {{"{name}", {n}{said}}}' + text[row.end(1):], f'"{name}" in {m.group(1)}'


# ---- the start ----

def skeleton(name: str, group: str, home: str, routine: str, does: List[Step]) -> Dict[str, str]:
    kind, up = "PeRe2" + "".join(p.capitalize() for p in name.split("_")), f"PE_ENEMY_{name.upper()}_RE2_H"
    told = [s for s in does if s.plays] or [Step(routine, [("own", 0)], [])]
    h = (f"#ifndef {up}\n#define {up}\n/* {home} {routine}, started by re_play_hook.py: it plays its moves in order and nothing else yet.\n"
         " * RE2's units, 30 frames a second. */\n\n"
         f"typedef struct {{ int on, step; }} {kind};\nvoid pe_re2_{name}_begin({kind} *r);\n"
         f"/* A frame: the move to show; -1 once it is over. `ended`: the one shown is at its end */\n"
         f"int pe_re2_{name}_step({kind} *r, int ended);\n#endif\n")
    rows = "".join(f"    {m[1]},   /* {s.name}, {m[0]}{': ' + '; '.join(s.does).replace('*/', '') if s.does and m == s.plays[0] else ''} */\n"
                   for s in told for m in s.plays)
    count = sum(len(s.plays) for s in told)
    c = (f'/* See pe_enemy_{name}_re2.h. */\n#include "pe_enemy_{name}_re2.h"\n\nstatic const int k_moves[] = {{\n{rows}}};\n'
         "enum { MOVES = sizeof k_moves / sizeof *k_moves };\n\n"
         f"void pe_re2_{name}_begin({kind} *r) {{ r->on = 1, r->step = 0; }}\n\n"
         f"int pe_re2_{name}_step({kind} *r, int ended) {{\n    if (r->on && ended && ++r->step == MOVES) r->on = 0;\n"
         "    return r->on ? k_moves[r->step] : -1;\n}\n")
    first = next(m[1] for s in told for m in s.plays)
    t = (f"/* {home} {routine} (pe_enemy_{name}_re2.h). */\n#include <assert.h>\n#include <stdio.h>\n#include \"pe_enemy_{name}_re2.h\"\n\n"
         f"int main(void) {{\n    {kind} r;\n    pe_re2_{name}_begin(&r);\n    assert(pe_re2_{name}_step(&r, 0) == {first});\n"
         f"    for (int i = 0; i < {count}; i++) assert(r.on && pe_re2_{name}_step(&r, 1) >= (i < {count - 1} ? 0 : -1));\n"
         f"    assert(!r.on && pe_re2_{name}_step(&r, 1) == -1);\n    puts(\"{name.replace('_', ' ')} ok\");\n    return 0;\n}}\n")
    return {f"enemy/pe_enemy_{name}_re2.h": h, f"enemy/pe_enemy_{name}_re2.c": c, f"tests/pe_enemy_{name}_test.c": t}


def start(root: Path, name: str, group: str, home: str, routine: str, does: List[Step], unplayed: List[moves.Move]) -> List[str]:
    if not re.fullmatch(r"[a-z][a-z0-9_]*", name):
        raise ValueError(f"'{name}' isn't a name for a file: small letters, digits and _")
    files = skeleton(name, group, home, routine, does)
    there = [f for f in files if (root / f).exists()]
    if there:
        raise ValueError(f"{', '.join(there)} already there: nothing was changed")
    lists = root / "tests" / "CMakeLists.txt"
    rules = root / "runtime" / "pe_re_battle_re2.c"
    done, text = [], read(rules)
    for m in unplayed:
        text, what = add_clip(text, group, m, name)
        done.append(f"clip {m[0]}:{m[1]}: {what}")
    test = name.replace("_", "-")
    after = "add_test(NAME enemy-flinch COMMAND test-enemy-flinch)\n"
    cmake = read(lists)
    if after not in cmake:
        raise ValueError("tests/CMakeLists.txt has no enemy-flinch test to go after: nothing was changed")
    cmake = cmake.replace(after, after + f"add_executable(test-enemy-{test} pe_enemy_{name}_test.c)\n"
                          f"target_link_libraries(test-enemy-{test} PRIVATE re-play-core)\n"
                          f"target_compile_options(test-enemy-{test} PRIVATE $<IF:$<BOOL:${{MSVC}}>,/UNDEBUG,-UNDEBUG>)\n"
                          f"add_test(NAME enemy-{test} COMMAND test-enemy-{test})\n", 1)
    for f, body in files.items():
        (root / f).write_text(body, encoding="utf-8")
    rules.write_text(text, encoding="utf-8")
    lists.write_text(cmake, encoding="utf-8")
    return done + [f"made {f}" for f in files] + [f"test enemy-{test} in tests/CMakeLists.txt"]


# ---- the page ----

def page(bio2: Path, target: str, name: Optional[str] = None, root: Path = PLUGIN) -> str:
    group_id, _, routine = target.partition(":")
    group = next((g for g in sort.enemies(bio2, root.parent) if g.group_id == group_id.upper()), None)
    if not group or not routine:
        raise ValueError(f"'{target}': an enemy and a routine, as EM10:Em10_mv0d")
    known = {r.name: r for r in group.routines}
    routine = next((n for n in known if n.lower() == routine.lower()), "")
    if not routine:
        raise ValueError(f"{group.group_id} has no such routine")
    files = moves.source(bio2, group.group_id)
    w = sort.web(files)
    head = sort.head_of(routine, w)
    names = [head] + sorted(n for n in known if n != head and n in w.pieces and sort.head_of(n, w) == head)
    played = {n: sorted(p.moves) for n, (_, p) in moves.re2_moves(bio2, group.group_id).items()}
    missing = next((r.missing for r in moves.reports(bio2) if r.group == group.group_id), {})
    unplayed = sorted({m for n in names for m in played.get(n, []) if m in missing})
    does = steps(names, w, played)
    at = known.get(head) or known[routine]
    out = [f"# {group.group_id}:{head} ({group.name}, {at.category})", ""]
    if at.ledger_status:
        out += [f"Ledger: {at.ledger_status} {at.ledger_note}", ""]
    out += [f"RE2: {at.file_name}:{at.line}-{at.end_line}" + (f", with {', '.join(names[1:])}" if names[1:] else ""), "", "## What sets it off"]
    out += [f"- {x}" for x in set_off(head, w)] or ["- nothing found"]
    out += ["", "## What it does, step by step"]
    out += [f"- {s.name}: " + "; ".join(([f"plays {', '.join(f'{b}:{n}' + (' (ours never does)' if (b, n) in unplayed else '') for b, n in s.plays)}"]
                                         if s.plays else []) + s.does) for s in does] or ["- no move, sound, speed or wait of its own"]
    out += ["", "## Where the ones beside it are"]
    out += [f"- {x}" for x in beside(head, w, known, root)] or ["- none of the ones beside it are ours yet"]
    rules = read(root / "runtime" / "pe_re_battle_re2.c")
    out += ["", "## To hook it up"]
    out += [f"- clip {b}:{n} goes in battle_clips (runtime/pe_re_battle_re2.c): {add_clip(rules, group.group_id, (b, n), 'name')[1]}" for b, n in unplayed]
    out += ["- its rule in enemy/ with a test, called from the host function above that runs the ones beside it",
            f"- the code itself: plugin/tools/audit/refresh.sh compare {group.group_id}:{head}",
            f"- check: plugin/tools/audit/verify.sh {group.group_id}",
            f'- done: plugin/tools/audit/refresh.sh triage {group.group_id}:{head} done "<the test, or seen: room, what>"']
    if name:
        out += ["", "## Started"] + [f"- {x}" for x in start(root, name, group.group_id, at.file_name, head, does, unplayed)]
        ledger = Path(audit.__file__).with_name("re2_audit_status.tsv")
        note = at.ledger_note or f"started: pe_enemy_{name}_re2.c, not called yet"
        audit.triage_ledger(ledger, audit.load_ledger(ledger), f"{group.group_id}:{head}", "todo", note)
        out += ["- ledger: todo", "- next: put the numbers above in, and call it from host-pe1/ (re-unwired fails until then)"]
    else:
        out += [f"- to have the files and clips made: plugin/tools/audit/refresh.sh hook {group.group_id}:{head} --start <name>"]
    return "\n".join(out)


def main() -> int:
    args = sys.argv[2:]
    if not args or (len(args) > 1 and (args[1] != "--start" or len(args) != 3)):
        print(__doc__)
        return 2
    try:
        print(page(Path(sys.argv[1]), args[0], args[2] if len(args) == 3 else None))
    except ValueError as e:
        sys.exit(str(e))
    return 0


if __name__ == "__main__":
    sys.exit(main())
