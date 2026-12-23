"""The map pack: text only, so none of the pack's or the game's art is in it. Same files as the game's HD
code reads (format 1, layout "map"), and signatures.tsv, which check uses and the game ignores."""
import json
import os
from . import kinds
from .match import signatures
from .project import ORIGINAL, rel_ok, write_text


def _rows(path):
    with open(path, encoding="utf-8") as f:
        for line in f:
            if line.strip() and line[0] != "#":
                yield tuple(line.rstrip("\r\n").split("\t"))


def write(project, items, share=False):
    """Counts: mapped, kept (originals), waiting. share: for other players, so without this one's folders: the game
    looks for the pack in theirs."""
    out = os.path.join(project.folder, "share" if share else "map")
    os.makedirs(out, exist_ok=True)
    rows, kept, waiting, seen = [], [], [], {}
    for item in items:
        path = project.result(item)
        name = f"{item['kind']}/{item['key']}"
        if path is None:
            waiting.append(f"{name}\t{item['status']}")
        elif path == ORIGINAL:
            kept.append(name)
        else:
            rows.append((item["kind"], item["key"], path, str(os.path.getsize(project.pack_path(path)))))
            seen[path] = (item["kind"], next(c["signature"] for c in item["candidates"] if c["path"] == path))
    info = project.info
    manifest = {"format": 1, "id": info["id"], "name": info.get("name", info["id"]), "author": info.get("author", ""),
                "version": info.get("version", ""), "games": [info["game"]], "layout": "map", "map": "map.tsv"}
    if not share:
        manifest["base"] = project.pack.replace(os.sep, "/")
    write_text(os.path.join(out, "hd-pack.json"), json.dumps(manifest, indent=2) + "\n")
    write_text(os.path.join(out, "map.tsv"),
               "# kind\tkey\tpath under base\tsize (tells two versions of a pack apart)\n" + "".join("\t".join(r) + "\n" for r in sorted(rows)))
    write_text(os.path.join(out, "signatures.tsv"), "# kind\tpath under base\tsignature\n" +
               "".join(f"{k}\t{p}\t{s}\n" for p, (k, s) in sorted(seen.items())))
    write_text(os.path.join(out, "report.txt"),
               f"mapped {len(rows)}, originals kept {len(kept)}, waiting for a choice {len(waiting)}\n"
               "\n# waiting for a choice (the original shows)\n" + "".join(w + "\n" for w in waiting) +
               "\n# originals kept\n" + "".join(k + "\n" for k in kept))
    return len(rows), len(kept), len(waiting)


def check(map_dir, pack, jobs=None):
    """Whether another copy or version of a pack fits a map: (fitting, [missing], [changed])."""
    fits, missing, changed, there = 0, [], [], {}
    for row in _rows(os.path.join(map_dir, "signatures.tsv")):
        if len(row) != 3 or not rel_ok(row[1]):
            raise ValueError("signatures.tsv: a bad line")
        if os.path.isfile(os.path.join(pack, row[1])):
            there.setdefault(row[0], []).append(row[1:])
        else:
            missing.append(row[1])
    for name, rows in there.items():
        kind = kinds.get(name)
        got = signatures(kind, [os.path.join(pack, rel) for rel, _ in rows], jobs)
        for (rel, want), have in zip(rows, got):
            if have is not None and kind.signature_near(have, want):
                fits += 1
            else:
                changed.append(rel)
    return fits, missing, changed
