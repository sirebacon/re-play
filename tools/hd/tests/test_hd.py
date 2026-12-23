"""python3 -m unittest discover -s tools/hd/tests: made-up pictures only, no disc or pack."""
import json
import os
import random
import sys
import tempfile
import threading
import unittest
import urllib.error
import urllib.request

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from PIL import Image, ImageDraw
from hdlib import kinds, mapfile, match, review
from hdlib.project import Project, key_ok, rel_ok


def room(seed, changed=False):
    r = random.Random(seed)
    im = Image.new("RGB", (320, 240), (40, 40, 40))
    d = ImageDraw.Draw(im)
    for _ in range(25):
        x, y = r.randrange(300), r.randrange(220)
        d.rectangle((x, y, x + r.randrange(20, 120), y + r.randrange(20, 90)), fill=tuple(r.randrange(256) for _ in "rgb"))
    if changed:
        d.rectangle((150, 110, 156, 118), fill=(255, 255, 255))
        d.rectangle((157, 110, 163, 118), fill=(0, 0, 0))
    return im


class Words(kinds.Kind):
    """Not a picture at all: shows the rest needs no change for another sort of asset."""
    name, original_exts, pack_exts = "test-words", ("txt",), ("txt",)

    def fingerprint(self, path):
        with open(path, encoding="utf-8") as f:
            return sorted(set(f.read().split()))

    def distance(self, a, b):
        return -len(set(a) & set(b))

    def score(self, a, b):
        return len(set(a) & set(b)) / len(set(a) | set(b))

    def signature(self, fp):
        return ",".join(fp)

    def preview(self, path):
        with open(path, "rb") as f:
            return "text/plain", f.read()


kinds.register(Words())


class HdTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = self.tmp.name

    def path(self, *parts):
        p = os.path.join(self.root, *parts)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        return p

    def original(self, camera, im):
        im.save(self.path("originals", "background", "room", "100", f"camera-{camera:02}.png"))

    def hd(self, name, im, pack="pack"):
        im.resize((1280, 960), Image.BICUBIC).save(self.path(pack, "bgd", name + ".png"))

    def project(self, kinds_={"background": ["bgd"]}):
        with open(self.path("work", "project.json"), "w") as f:
            json.dump({"id": "t", "game": "re2", "originals": "../originals", "pack": "../pack", "kinds": kinds_}, f)
        return Project(self.path("work", "x")[:-2])

    def rooms(self):
        for i in range(4):
            self.original(i, room(i))
        self.original(4, Image.new("RGB", (320, 240)))
        self.original(5, room(99))
        self.hd("AAA", room(0))
        self.hd("BBB", room(1))
        self.hd("BBB_copy", room(1))
        self.hd("CCC", room(2, True))
        self.hd("DDD", room(2))
        self.hd("EEE", room(3))
        with open(self.path("pack", "bgd", "broken.png"), "w") as f:
            f.write("no picture")
        return self.project()

    def test_matching(self):
        items = match.match(self.rooms(), 2)
        got = [(i["status"], i["candidates"][0]["path"] if i["candidates"] else None) for i in items]
        self.assertEqual(got, [("sure", "bgd/AAA.png"), ("sure", "bgd/BBB.png"), ("lookalike", "bgd/DDD.png"),
                               ("sure", "bgd/EEE.png"), ("blank", None), ("none", None)])
        with open(self.path("work", "matches.json")) as f:
            self.assertEqual(json.load(f)["kinds"]["background"]["unreadable"], ["bgd/broken.png"])

    def rows(self):
        with open(self.path("work", "map", "map.tsv")) as f:
            return [l.rstrip("\n").split("\t") for l in f if l[0] != "#"]

    def test_choices_and_map(self):
        p = self.rooms()
        items = match.match(p, 2)
        self.assertEqual(mapfile.write(p, items), (3, 2, 1))
        self.assertNotIn("room/100/camera-02", [r[1] for r in self.rows()])
        p.decide(items[2], "bgd/CCC.png")
        with self.assertRaises(ValueError):
            p.decide(items[2], "../../secret")
        p = Project(p.folder)                                  # a choice survives reopening and matching again
        items = match.match(p, 2)
        self.assertEqual(mapfile.write(p, items), (4, 2, 0))
        self.assertIn(["background", "room/100/camera-02", "bgd/CCC.png"], self.rows())
        p.decide(items[0], "")
        self.assertEqual(mapfile.write(p, items), (3, 3, 0))
        p.decide(items[0], None)
        self.assertEqual(mapfile.write(p, items), (4, 2, 0))

    def test_another_version(self):
        p = self.rooms()
        mapfile.write(p, match.match(p, 2))
        self.hd("AAA", room(0), "pack2")
        self.hd("BBB", room(50), "pack2")
        got = mapfile.check(self.path("work", "map", "x")[:-2], self.path("pack2", "x")[:-2], 2)
        self.assertEqual(got, (1, ["bgd/EEE.png"], ["bgd/BBB.png"]))

    def test_a_kind_that_is_no_picture(self):
        for folder, name, text in (("originals/test-words", "a", "one two three four five"),
                                   ("pack/w", "X", "one two three four five"), ("pack/w", "Y", "six seven")):
            with open(self.path(*folder.split("/"), name + ".txt"), "w") as f:
                f.write(text)
        p = self.project({"test-words": ["w"]})
        self.assertEqual(mapfile.write(p, match.match(p, 1)), (1, 0, 0))
        self.assertEqual(self.rows(), [["test-words", "a", "w/X.txt"]])

    def test_names(self):
        self.assertTrue(key_ok("room/10b/camera-02") and rel_ok("hires/bgd/A B.webp"))
        for bad in ("", "/a", "a/", "a//b", "../a", "a/..", "A", "a\n"):
            self.assertFalse(key_ok(bad), bad)
        for bad in ("", "/a", "a//b", "../a", "c:/a", "a\\b", "a\tb"):
            self.assertFalse(rel_ok(bad), bad)

    def test_page(self):
        p = self.rooms()
        match.match(p, 2)
        server = review.make_server(p)
        threading.Thread(target=server.serve_forever, daemon=True).start()
        self.addCleanup(server.server_close)
        self.addCleanup(server.shutdown)
        base = f"http://127.0.0.1:{server.server_port}"

        def ask(path, body=None, **headers):
            r = urllib.request.Request(base + path, None if body is None else json.dumps(body).encode(),
                                       {"Content-Type": "application/json", **headers})
            try:
                with urllib.request.urlopen(r) as got:
                    return got.status, got.headers["Content-Type"], got.read()
            except urllib.error.HTTPError as e:
                with e:
                    return e.code, "", e.read()
        self.assertEqual(ask("/")[0], 200)
        self.assertEqual(len(json.loads(ask("/items")[2])["items"]), 6)
        self.assertEqual(ask("/file/2/original")[:2], (200, "image/png"))
        self.assertEqual(ask("/file/2/1")[:2], (200, "image/png"))
        for bad in ("/file/2/9", "/file/99/0", "/file/2/../../x", "/project.json", "/file/2/-1"):
            self.assertEqual(ask(bad)[0], 404, bad)
        self.assertEqual(ask("/decide", {"id": 2, "choice": "bgd/CCC.png"})[0], 200)
        for bad in ({"id": 2, "choice": "x"}, {"id": -1, "choice": ""}, {"id": True, "choice": ""}, [], {}):
            self.assertEqual(ask("/decide", bad)[0], 400, bad)
        self.assertEqual(ask("/decide", {"id": 2, "choice": ""}, Origin="http://elsewhere.example")[0], 403)
        self.assertEqual(ask("/items", Host="elsewhere.example")[0], 403)
        self.assertEqual(Project(p.folder).decisions, {"background/room/100/camera-02": "bgd/CCC.png"})
        self.assertEqual(json.loads(ask("/map", {})[2]), {"mapped": 4, "kept": 2, "waiting": 0})


if __name__ == "__main__":
    unittest.main()
