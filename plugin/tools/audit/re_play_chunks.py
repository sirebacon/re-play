"""C source cut into its top-level pieces (functions, tables, types), each with the comment right above it."""
from __future__ import annotations

import re
from dataclasses import dataclass
from pathlib import Path
from typing import List, Tuple

PLUGIN = Path(__file__).resolve().parents[2]
OURS = ("runtime", "host-pe1", "enemy", "import", "world", "shim")
TOKEN = re.compile(r"[A-Za-z_]\w*")
_SKIP = re.compile(r"""//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])*'""", re.S)
_PREPROCESSOR = re.compile(r"(?m)^[ \t]*#(?:[^\n\\]|\\.|\\\n)*")


def blank(text: str, comments_only: bool = False, strings_only: bool = False) -> str:
    """Comments and strings as spaces, so every offset and line stays where it was (or only one of the two)."""
    def spaces(m: "re.Match[str]") -> str:
        if comments_only and m.group(0)[0] != "/":
            return m.group(0)
        if strings_only and m.group(0)[0] == "/":
            return m.group(0)
        return re.sub(r"[^\n]", " ", m.group(0))
    return _SKIP.sub(spaces, text)


@dataclass
class Chunk:
    name: str
    line: int          # first line shown, its comment included
    end_line: int
    text: str
    code_line: int     # first line of the code itself
    is_function: bool


def _name(code: str) -> Tuple[str, bool]:
    head = code.split("{", 1)[0]
    pointer = re.search(r"\(\s*\*\s*([A-Za-z_]\w*)", head) if "=" in head else None
    if pointer:
        return pointer.group(1), False
    table = re.match(r"[^=(]*?([A-Za-z_]\w*)\s*(?:\[[^=]*\]\s*)*=", head, re.S)
    if table:
        return table.group(1), False
    call = re.search(r"([A-Za-z_]\w*)\s*\(", head)
    if call and not head.lstrip().startswith("typedef"):
        return call.group(1), "{" in code
    names = TOKEN.findall(head) or [""]
    tail = TOKEN.findall(code.rsplit("}", 1)[-1]) if "}" in code else []
    return (tail or names)[-1], False


def chunks(text: str) -> List[Chunk]:
    code = _PREPROCESSOR.sub(lambda m: re.sub(r"[^\n]", " ", m.group(0)), blank(text))
    lines, code_lines = text.split("\n"), code.split("\n")
    found, depth, start = [], 0, 0
    i, n = 0, len(code)
    while i < n:
        ch = code[i]
        if ch == "{":
            depth += 1
        elif ch == "}":
            depth = max(0, depth - 1)
        body_ends = ch == "}" and depth == 0 and not re.match(r"\s*[\w;,=\[*]", code[i + 1:i + 80].split("\n", 1)[0])
        if (ch == ";" and depth == 0) or body_ends:
            piece = code[start:i + 1]
            if piece.strip(" \n\t;"):
                first = code.count("\n", 0, start + len(piece) - len(piece.lstrip()))
                last = code.count("\n", 0, i)
                top = first
                while top > 0 and lines[top - 1].strip() and not code_lines[top - 1].strip() and \
                        not lines[top - 1].lstrip().startswith("#"):
                    top -= 1
                name, is_function = _name(piece.strip())
                found.append(Chunk(name, top + 1, last + 1, "\n".join(lines[top:last + 1]), first + 1, is_function))
            start = i + 1
        i += 1
    return found


def our_sources(root: Path = PLUGIN) -> List[Path]:
    return [p for d in OURS if (root / d).is_dir() for ext in ("*.c", "*.h") for p in sorted((root / d).rglob(ext))]


def read(path: Path) -> str:
    return path.read_bytes().decode("utf-8", errors="replace").replace("\r\n", "\n")
