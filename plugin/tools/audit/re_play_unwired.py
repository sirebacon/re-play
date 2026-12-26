#!/usr/bin/env python3
"""Functions of the plugin that nothing in the plugin calls: written, perhaps tested, and never run in the game.

A comment that names an RE2 routine makes the Bio2 audit count it as covered, whether or not the code under it is
ever reached. This looks at the code instead. Known ones, with why, are in unwired_known.txt; one that isn't
listed there, or a listed one that is called now, fails (CTest re-unwired).

    python3 plugin/tools/audit/re_play_unwired.py            # what is new or stale
    python3 plugin/tools/audit/re_play_unwired.py --all      # every one, with its note
"""
import collections
import re
import sys
from pathlib import Path

PLUGIN = Path(__file__).resolve().parents[2]
KNOWN = Path(__file__).with_name("unwired_known.txt")
LOOKED_AT = ("runtime", "host-pe1", "enemy")
CALLERS = LOOKED_AT + ("import", "shim")
DEFINITION = re.compile(r"(?m)^(?!static\b)(?!typedef\b)[A-Za-z_][\w ]*[ *]+(pe_\w+)\s*\([^;{}]*\)\s*\{")


def code_only(text):
    text = re.sub(r"//[^\n]*|/\*.*?\*/", " ", text, flags=re.S)
    return re.sub(r'"(?:\\.|[^"\\\n])*"', '""', text)


def unwired():
    code = {p: code_only(p.read_text(encoding="utf-8", errors="replace"))
            for d in CALLERS for p in sorted((PLUGIN / d).rglob("*.c"))}
    # a header's inline functions and macros call too; its declarations don't
    for d in CALLERS:
        for p in sorted((PLUGIN / d).rglob("*.h")):
            text = code_only(p.read_text(encoding="utf-8", errors="replace"))
            code[p] = "\n".join(re.findall(r"(?m)^\s*#\s*define.*(?:\\\n.*)*|\{[^{}]*\}", text))
    uses = collections.Counter()
    for text in code.values():
        uses.update(re.findall(r"\bpe_\w+", text))
    found = {}
    for path, text in code.items():
        if path.suffix != ".c" or path.relative_to(PLUGIN).parts[0] not in LOOKED_AT:
            continue
        for match in DEFINITION.finditer(text):
            if uses[match.group(1)] == 1:
                found[match.group(1)] = path.relative_to(PLUGIN).as_posix()
    return found


def known():
    notes = {}
    for line in KNOWN.read_text(encoding="utf-8").splitlines():
        if line.strip() and not line.startswith("#"):
            name, _, note = line.partition("\t")
            notes[name.strip()] = note.strip()
    return notes


def main():
    found, notes = unwired(), known()
    if "--all" in sys.argv:
        for name, path in sorted(found.items(), key=lambda item: (item[1], item[0])):
            print(f"{path}: {name}\t{notes.get(name, 'NOT LISTED')}")
        return 0
    fresh, stale = sorted(set(found) - set(notes)), sorted(set(notes) - set(found))
    for name in fresh:
        print(f"{found[name]}: {name} is never called by the plugin: connect it, or list it with why in {KNOWN.name}")
    for name in stale:
        print(f"{KNOWN.name}: {name} is called now, or gone: take it off the list")
    if not fresh and not stale:
        print(f"unwired: none new ({len(found)} known)")
    return 1 if fresh or stale else 0


if __name__ == "__main__":
    sys.exit(main())
