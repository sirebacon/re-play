"""A project: one pack matched to one game, in a work folder outside the repository (it is made from the
player's own files). project.json is written by hand; the rest here:

  matches.json    what the matcher found
  decisions.json  what a person chose; survives matching again
  map/            the map pack: hd-pack.json, map.tsv, signatures.tsv, report.txt"""
import json
import os
import re

KEY = re.compile(r"[a-z0-9_.-]+(/[a-z0-9_.-]+)*\Z")
ORIGINAL = ""                   # a decision to keep the original


def key_ok(key):
    return len(key) < 160 and bool(KEY.match(key)) and not any(p.strip(".") == "" for p in key.split("/"))


def rel_ok(path):
    parts = path.split("/")
    return bool(path) and not set(path) & set("\\:\t\r\n") and all(p not in ("", ".", "..") for p in parts)


def write_text(path, text):
    """All of it or none: a stop halfway never loses decisions."""
    with open(path + ".new", "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    os.replace(path + ".new", path)


def files_under(root, exts):
    """Relative paths with one of the extensions, in name order."""
    found = []
    for folder, dirs, names in os.walk(root):
        dirs.sort()
        for n in names:
            if os.path.splitext(n)[1][1:].lower() in exts:
                found.append(os.path.relpath(os.path.join(folder, n), root).replace(os.sep, "/"))
    return sorted(found)


class Project:
    def __init__(self, folder):
        self.folder = os.path.abspath(folder)
        self.info = self._read("project.json", None)
        if self.info is None:
            raise ValueError(f"no project.json in {self.folder} (see tools/hd/README.md)")
        for k in ("id", "game", "originals", "pack", "kinds"):
            if not self.info.get(k):
                raise ValueError(f"project.json: no {k!r}")
        self.originals = self._folder("originals")
        self.pack = self._folder("pack")
        self.kinds = self.info["kinds"]             # kind: the folders of the pack to look in
        self.decisions = self._read("decisions.json", {})

    def _folder(self, key):
        path = os.path.normpath(os.path.join(self.folder, self.info[key]))
        if not os.path.isdir(path):
            raise ValueError(f"project.json: {key} folder {path} isn't there")
        return path

    def _read(self, name, default):
        try:
            with open(os.path.join(self.folder, name), encoding="utf-8") as f:
                return json.load(f)
        except FileNotFoundError:
            return default

    def _write(self, name, value):
        write_text(os.path.join(self.folder, name), json.dumps(value, indent=1, sort_keys=True) + "\n")

    def original_files(self, kind):
        """[(key, path)]"""
        root = os.path.join(self.originals, kind.name)
        rows = [(os.path.splitext(r)[0].lower(), os.path.join(root, r)) for r in files_under(root, kind.original_exts)]
        for key, path in rows:
            if not key_ok(key):
                raise ValueError(f"{path}: not a key the game can use")
        return rows

    def pack_files(self, kind):
        """[path under the pack]"""
        found = set()
        for folder in self.kinds[kind.name]:
            if not rel_ok(folder):
                raise ValueError(f"project.json: folder {folder!r} isn't inside the pack")
            found.update(f"{folder}/{r}" for r in files_under(os.path.join(self.pack, folder), kind.pack_exts))
        return sorted(found)

    def pack_path(self, rel):
        return os.path.join(self.pack, rel)

    def matches(self):
        m = self._read("matches.json", None)
        if m is None:
            raise ValueError("nothing matched yet: run match first")
        return m

    def save_matches(self, matches):
        self._write("matches.json", matches)

    def decide(self, item, choice):
        """choice: a pack path the item offers, ORIGINAL, or None to undo."""
        name = f"{item['kind']}/{item['key']}"
        if choice is None:
            self.decisions.pop(name, None)
        elif choice == ORIGINAL or choice in [c["path"] for c in item["candidates"]]:
            self.decisions[name] = choice
        else:
            raise ValueError("not one of the choices")
        self._write("decisions.json", self.decisions)

    def result(self, item):
        """The path used, ORIGINAL, or None while it waits for a person."""
        choice = self.decisions.get(f"{item['kind']}/{item['key']}")
        if choice == ORIGINAL or choice in [c["path"] for c in item["candidates"]]:
            return choice
        if item["status"] == "sure":
            return item["candidates"][0]["path"]
        return None if item["status"] in REVIEW else ORIGINAL


# What a match can be. "sure" is used as it is; the REVIEW ones wait for a person, the original showing till then.
REVIEW = ("lookalike", "likely", "weak")
STATUSES = ("sure",) + REVIEW + ("none", "blank")
