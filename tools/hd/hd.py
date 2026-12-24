#!/usr/bin/env python3
"""Fits an HD pack the player has to a game's original assets. See README.md beside this file."""
import argparse
import collections
import sys
import time

from hdlib import kinds, mapfile, match, review
from hdlib.project import Project, STATUSES


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    sub = ap.add_subparsers(dest="command", required=True)
    sub.add_parser("kinds", help="list the kinds of asset known")
    for name, text in (("match", "find each original's file in the pack"), ("review", "choose the unsure ones"),
                       ("map", "write the map from the matches and choices")):
        p = sub.add_parser(name, help=text)
        p.add_argument("project", help="the project's work folder")
        if name == "match":
            p.add_argument("--jobs", type=int, help="processes to use")
        if name == "map":
            p.add_argument("--share", action="store_true", help="for other players: write it to share/, naming no folder of yours")
        if name == "review":
            p.add_argument("--port", type=int, default=8765)
    p = sub.add_parser("check", help="see if another copy or version of a pack fits a map")
    p.add_argument("map")
    p.add_argument("pack")
    a = ap.parse_args()
    if a.command == "kinds":
        print("\n".join(kinds.names()))
    elif a.command == "match":
        began = time.monotonic()
        items = match.match(Project(a.project), a.jobs)
        counts = collections.Counter((i["kind"], i["status"]) for i in items)
        for k in sorted({i["kind"] for i in items}):
            print(f"{k}: " + ", ".join(f"{s} {counts[k, s]}" for s in STATUSES))
        print(f"{len(items)} originals in {time.monotonic() - began:.0f} s")
    elif a.command == "map":
        project = Project(a.project)
        print("mapped %d, originals kept %d, waiting for a choice %d" % mapfile.write(project, project.matches()["items"], a.share))
    elif a.command == "check":
        fits, missing, changed = mapfile.check(a.map, a.pack)
        print(f"fits {fits}, missing {len(missing)}, changed {len(changed)}")
        for word, rows in (("missing", missing), ("changed", changed)):
            for r in rows:
                print(f"{word}\t{r}")
        return 1 if missing or changed else 0
    elif a.command == "review":
        server = review.make_server(Project(a.project), a.port)
        print(f"http://127.0.0.1:{server.server_port}/  (Ctrl+C to stop)", flush=True)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (ValueError, OSError) as e:
        sys.exit(f"hd: {e}")
