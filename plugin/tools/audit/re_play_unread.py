#!/usr/bin/env python3
"""Room data we take in and never use.

Reading a value is not using it: a body's start clip was read from every room for months and nobody ever played it.
Two lists, by the code alone (no disc, nothing copied from one):

  field    a member of one of our structs that our code fills and nothing ever looks at
  operand  a byte of a script command (SCE0-2.C) our handler steps over without reading

Known ones, with why, are in unread_known.txt; a new one, or a listed one that is used now, fails (CTest re-unread).
A field is looked up by its name alone, so two structs that share a name can hide one: this finds, it doesn't prove.

    python3 plugin/tools/audit/re_play_unread.py             # what is new or stale
    python3 plugin/tools/audit/re_play_unread.py --all       # every one, with its note
"""
from __future__ import annotations

import re
import sys
from pathlib import Path
from typing import Dict, List, Set, Tuple

sys.path.insert(0, str(Path(__file__).resolve().parent))
from re_play_chunks import PLUGIN, blank, chunks, our_sources, read  # noqa: E402
from re_play_rdt_audit import RE2_OP_SIZES, load_op_names  # noqa: E402

KNOWN = Path(__file__).with_name("unread_known.txt")
HEADERS = ("runtime", "enemy", "host-pe1")
WRITE = re.compile(r"\s*(?:\[[^\]=]*\]\s*)*(?:=(?!=)|(?:\+\+|--)\s*[;,]|[-+|&^*/]=|<<=|>>=)")
THROUGH = re.compile(r"\*\s*\w+(?:\s*(?:\.|->)\s*\w+)*\s*$")         # `*x->p = 1` looks p up, and fills what it points at
WIDTH = {"S16": 2, "U16": 2, "S32": 4, "U32": 4, "SHORT": 2, "USHORT": 2, "LONG": 4, "ULONG": 4}


def members(code: str) -> List[Tuple[str, str]]:
    """(struct, member) of every struct typed in `code` (comments already blank)."""
    out = []
    for m in re.finditer(r"typedef struct(?:\s+\w+)?\s*\{", code):
        depth, i = 1, m.end()
        while i < len(code) and depth:
            depth += {"{": 1, "}": -1}.get(code[i], 0)
            i += 1
        name = re.match(r"\s*(\w+)", code[i:])
        if not name:
            continue
        for line in re.split(r";", code[m.end():i - 1]):
            line = re.sub(r"^.*[{}]", "", line, flags=re.S).strip()
            if not line or "(" in line:                     # a function the host fills in: re-unwired's business
                continue
            for part in line.split(","):
                member = re.search(r"(\w+)\s*(?:\[[^\]]*\]\s*)*(?::\s*\d+\s*)?$", part.strip())
                if member and not member.group(1).isdigit():
                    out.append((name.group(1), member.group(1)))
    return out


def fields(root: Path = PLUGIN) -> Dict[str, str]:
    """Filled and never looked at: "Struct.member" -> the header."""
    text = {p: blank(read(p)) for p in our_sources(root)}
    writes: Set[str] = set()
    reads: Set[str] = set()
    for code in text.values():
        for m in re.finditer(r"(?:\.|->)\s*([A-Za-z_]\w*)", code):
            # `x.a = 1;`, `{.a = 1}` and `x.a++;` fill it; anything else may look at it
            fills = WRITE.match(code, m.end()) and not THROUGH.search(code, max(0, m.start() - 80), m.start())
            (writes if fills else reads).add(m.group(1))
    found = {}
    for p, code in text.items():
        if p.suffix != ".h" or p.relative_to(root).parts[0] not in HEADERS:
            continue
        for struct, member in members(code):
            if member in writes and member not in reads:
                found[f"{struct}.{member}"] = p.relative_to(root).as_posix()
    return found


def handlers(root: Path = PLUGIN) -> Dict[int, str]:
    codes = {name: code for code, name in load_op_names(root.parent).items()}
    table = blank(read(root / "runtime/pe_re_sce.c"))
    return {codes[m.group(1)]: m.group(2)
            for m in re.finditer(r"\[PE_RE2_OP_(\w+)\]\s*=\s*([A-Za-z_]\w*)", table) if m.group(1) in codes}


def operands_read(body: str) -> Tuple[Set[int], bool]:
    """The operand bytes a handler reads by number, and whether it hands the command on whole."""
    ptr = {"Data"}
    for m in re.finditer(r"\*\s*(\w+)\s*=\s*(?:\([^()]*\)\s*)?\w+->Data\b", body):
        ptr.add(m.group(1))
    names = "|".join(sorted(ptr))
    got: Set[int] = set()
    for m in re.finditer(rf"\b(?:{names})\s*\[\s*(\d+|0x[0-9A-Fa-f]+)\s*\]", body):
        got.add(int(m.group(1), 0))
    rest = body
    for m in re.finditer(rf"\b(S16|U16|S32|U32)\s*\(\s*(?:\w+->)?(?:{names})\s*(?:\+\s*(\d+))?\s*\)", body):
        at = int(m.group(2) or 0)
        got.update(range(at, at + WIDTH[m.group(1)]))
        rest = rest.replace(m.group(0), " ")
    for m in re.finditer(rf"\*\s*\(\s*(?:const\s+)?(\w+)\s*\*\s*\)\s*\(?\s*(?:\w+->)?(?:{names})\s*(?:\+\s*(\d+))?", body):
        at = int(m.group(2) or 0)
        got.update(range(at, at + WIDTH.get(m.group(1), 1)))
        rest = rest.replace(m.group(0), " ")
    # what is left: the pointer itself used some other way (an argument, a loop, a struct laid over it, moved on in steps)
    rest = re.sub(rf"\b(?:{names})\s*\[\s*(?:\d+|0x[0-9A-Fa-f]+)\s*\]", " ", rest)
    rest = re.sub(r"\w+->Data\s*\+=\s*\d+\s*;", " ", rest)
    rest = re.sub(rf"\*\s*\w+\s*=\s*(?:\([^()]*\)\s*)?\w+->Data\s*;", " ", rest)
    rest = re.sub(rf"\*\s*(?:{names})\b(?!\s*\+)", " ", rest)
    return got, bool(re.search(rf"\b(?:{names})\b", rest))


def operands(root: Path = PLUGIN) -> Dict[str, str]:
    """Stepped over: "OP_NAME+byte" -> the handler."""
    names = load_op_names(root.parent)
    source = read(root / "runtime/pe_re_sce.c")
    bodies = {c.name: blank(c.text) for c in chunks(source) if c.is_function}
    found = {}
    for code, handler in handlers(root).items():
        size = RE2_OP_SIZES[code] if code < len(RE2_OP_SIZES) else 0
        if handler not in bodies or size < 2:
            continue
        body = bodies[handler]
        for callee in re.findall(r"\b([A-Za-z_]\w*)\s*\(\s*(?:task|pSce|pTask)\b", body.split("{", 1)[-1]):
            if callee != handler:                           # the command handed on: what it reads there counts
                body += "\n" + bodies.get(callee, " task->Data ")
        got, whole = operands_read(body)
        if whole:
            continue
        for byte in range(1, size):
            if byte not in got:
                found[f"{names[code]}+{byte}"] = f"runtime/pe_re_sce.c {handler}"
    return found


def known(path: Path = KNOWN) -> Dict[str, str]:
    notes = {}
    if path.is_file():
        for line in path.read_text(encoding="utf-8").splitlines():
            if line.strip() and not line.startswith("#"):
                name, _, note = line.partition("\t")
                notes[name.strip()] = note.strip()
    return notes


def main() -> int:
    found = {f"field {k}": v for k, v in fields().items()}
    found.update({f"operand {k}": v for k, v in operands().items()})
    notes = known()
    if "--all" in sys.argv:
        for name, where in sorted(found.items()):
            print(f"{name}\t{where}\t{notes.get(name, 'NOT LISTED')}")
        return 0
    fresh, stale = sorted(set(found) - set(notes)), sorted(set(notes) - set(found))
    for name in fresh:
        print(f"{found[name]}: {name} is taken in and never used: use it, or list it with why in {KNOWN.name}")
    for name in stale:
        print(f"{KNOWN.name}: {name} is used now, or gone: take it off the list")
    if not fresh and not stale:
        print(f"unread: none new ({len(found)} known)")
    return 1 if fresh or stale else 0


if __name__ == "__main__":
    sys.exit(main())
