"""python3 -m unittest discover -s tools/hd/tests: made-up pictures only, no disc or pack."""
import json
import os
import random
import shutil
import struct
import subprocess
import sys
import tempfile
import threading
import unittest
import urllib.error
import urllib.request
import zlib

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
            rows = [l.rstrip("\n").split("\t") for l in f if l[0] != "#"]
        for r in rows:
            self.assertEqual(int(r.pop()), os.path.getsize(self.path("pack", *r[2].split("/"))))
        return rows

    def test_choices_and_map(self):
        p = self.rooms()
        items = match.match(p, 1)
        self.assertEqual(mapfile.write(p, items), (3, 2, 1))
        self.assertNotIn("room/100/camera-02", [r[1] for r in self.rows()])
        p.decide(items[2], "bgd/CCC.png")
        with self.assertRaises(ValueError):
            p.decide(items[2], "../../secret")
        p = Project(p.folder)                                  # a choice survives reopening and matching again
        items = match.match(p, 1)
        self.assertEqual(mapfile.write(p, items), (4, 2, 0))
        self.assertIn(["background", "room/100/camera-02", "bgd/CCC.png"], self.rows())
        p.decide(items[0], "")
        self.assertEqual(mapfile.write(p, items), (3, 3, 0))
        p.decide(items[0], None)
        self.assertEqual(mapfile.write(p, items), (4, 2, 0))

    def test_a_map_to_share(self):
        p = self.rooms()
        self.assertEqual(mapfile.write(p, match.match(p, 1), share=True), (3, 2, 1))
        for name in os.listdir(self.path("work", "share", "x")[:-2]):
            with open(self.path("work", "share", name)) as f:
                self.assertNotIn(self.root, f.read())

    def test_another_version(self):
        p = self.rooms()
        mapfile.write(p, match.match(p, 1))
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

    def names(self, **rows):
        with open(self.path("work", "names.tsv"), "w") as f:
            f.write("# a comment\nother\tx\ty\n")
            f.writelines(f"background\troom/100/camera-{k[1:]}\t{v}\n" for k, v in rows.items())
        with open(self.path("work", "project.json")) as f:
            info = json.load(f)
        with open(self.path("work", "project.json"), "w") as f:
            json.dump({**info, "names": {"background": "names.tsv"}}, f)
        return Project(self.path("work", "x")[:-2])

    def test_exact_names(self):
        self.rooms()
        p = self.names(c00="aaa", c01="BBB_copy", c02="CCC", c03="GONE", c04="GONE2")
        items = match.match(p, 1)
        self.assertEqual([i["status"] for i in items], ["exact", "exact", "exact", "absent", "blank", "none"])
        self.assertEqual(mapfile.write(p, items), (3, 3, 0))
        self.assertEqual([r[2] for r in self.rows()], ["bgd/AAA.png", "bgd/BBB_copy.png", "bgd/CCC.png"])
        self.assertEqual(mapfile.check(self.path("work", "map", "x")[:-2], p.pack, 1), (3, [], []))

    def test_several_lists_of_names(self):
        """Two versions of a game: the first list's name is used where the pack has it, else the second's."""
        self.rooms()
        self.names(c00="AAA", c01="GONE", c03="EEE")
        with open(self.path("work", "more.tsv"), "w") as f:
            f.write("background\troom/100/camera-00\tBBB\nbackground\troom/100/camera-01\tBBB\n"
                    "background\troom/100/camera-02\tDDD\nbackground\troom/100/camera-05\tGONE\n")
        with open(self.path("work", "project.json")) as f:
            info = json.load(f)
        with open(self.path("work", "project.json"), "w") as f:
            json.dump({**info, "names": {"background": ["names.tsv", "more.tsv"]}}, f)
        items = match.match(Project(self.path("work", "x")[:-2]), 1)
        self.assertEqual([i["status"] for i in items], ["exact", "exact", "exact", "exact", "blank", "absent"])
        self.assertEqual([i["candidates"][0]["path"] for i in items[:4]],
                         ["bgd/AAA.png", "bgd/BBB.png", "bgd/DDD.png", "bgd/EEE.png"])

    def test_model_textures(self):
        im = room(7).resize((128, 256))
        im.save(self.path("originals", "model_texture", "enemy", "em10", "strip-1.png"))
        im.resize((512, 1024), Image.BICUBIC).save(self.path("pack", "skin", "X.webp"), lossless=True)
        p = self.project({"model_texture": ["skin"]})
        self.assertEqual(mapfile.write(p, match.match(p, 1)), (1, 0, 0))
        self.assertEqual(self.rows(), [["model_texture", "enemy/em10/strip-1", "skin/X.webp"]])
        self.assertEqual(kinds.get("model_texture").label("enemy/em10/strip-1"), "enemy/em10, part 2")

    def test_another_game(self):
        """Other keys, another shape, folders with the same names in them: nothing here is any one game's."""
        for i, (key, where) in enumerate((("area01/map_002", "town/001"), ("area02/map_002", "cave/001"),
                                          ("title", "menu/title"))):
            im = room(i + 20).resize((512, 224))
            im.save(self.path("originals", "background", *(key + ".png").split("/")))
            im.resize((1536, 672)).save(self.path("pack", "textures", *(where + ".webp").split("/")), lossless=True)
        p = self.project({"background": ["textures"]})
        want = [["background", "area01/map_002", "textures/town/001.webp"],
                ["background", "area02/map_002", "textures/cave/001.webp"],
                ["background", "title", "textures/menu/title.webp"]]
        self.assertEqual(mapfile.write(p, match.match(p, 1)), (3, 0, 0))
        self.assertEqual(self.rows(), want)
        self.assertEqual(kinds.get("background").label("area01/map_002"), "area01/map_002")
        with open(self.path("work", "project.json")) as f:
            info = json.load(f)
        with open(self.path("work", "project.json"), "w") as f:
            json.dump({**info, "names": {"background": "names.tsv"}}, f)

        def exact(first):
            with open(self.path("work", "names.tsv"), "w") as f:
                f.write(f"background\tarea01/map_002\t{first}\nbackground\tarea02/map_002\ttextures/cave/001\n"
                        "background\ttitle\ttitle\n")
            return match.match(Project(p.folder), 1)
        self.assertEqual([i["status"] for i in exact("textures/town/001")], ["exact"] * 3)
        with self.assertRaisesRegex(ValueError, "give its folder too"):
            exact("001")

    def test_a_pack_in_another_format(self):
        self.original(0, room(0))
        with open(self.path("pack", "bgd", "a.dds"), "w") as f:
            f.write("DDS")
        with self.assertRaisesRegex(ValueError, "1 .dds"):
            match.match(self.project(), 1)

    def test_names_for_something_else(self):
        self.rooms()
        with self.assertRaisesRegex(ValueError, "another game version or pack"):
            match.match(self.names(c00="BBB", c01="AAA", c03="CCC"), 1)
        for bad in ("../x", "a\tb", ""):
            with self.assertRaises(ValueError):
                match.match(self.names(c00=bad), 1)

    @unittest.skipUnless(shutil.which("cc"), "no C compiler")
    def test_pc_names(self):
        """A made-up ROOMCUT.BIN: packed here by hand, unpacked and named by the program."""
        exe, src = self.path("pc", "names"), os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "names")
        subprocess.run(["cc", "-std=c11", "-O1", "-Wall", "-Wextra", "-Werror", "-o", exe,
                        os.path.join(src, "re2_pc_names.c")], check=True)

        def number(v):
            return "0" * (v.bit_length() - 1) + f"{v:b}"
        # Every one of the 512 tokens has a 9-bit code; the one distance code is 1: two bytes back, one pixel.
        tables = ("0" * 9 + "1" + number(1) + "1" + number(1) + "0" * 5 + "1" + number(1) + "0" + number(511) +
                  "0" + "1" + number(1) + "1" + number(1) + "0" * 13)
        r = random.Random(5)
        first = [r.randrange(0x8000) for _ in range(5000)]
        tokens = [b for v in first for b in struct.pack("<H", v)]
        stream = tables + "".join(f"{t:09b}" for t in tokens)
        left, copies = 256 * 240 * 2 - len(tokens), 0
        while left > 0:                                         # the last pixel over and over: 258 bytes a time
            stream, left, copies = stream + "111111111" + "0", left - 258, copies + 1
        blocks = "".join(f"{b:08b}" for b in struct.pack("<H", len(tokens) + copies))
        bits = blocks + stream + "0" * 16
        packed = b"head" + int(bits.ljust(-(-len(bits) // 8) * 8, "0"), 2).to_bytes(-(-len(bits) // 8), "big")
        want = b"".join(bytes((v << 3 | v >> 2) for v in (p >> 10 & 31, p >> 5 & 31, p & 31)) + b"\xff"
                        for p in first + [first[-1]] * (256 * 240 - 5000)) + bytes(256 * 4 * 16)
        slots = 16 * 33
        table = [slots * 4] * (slots - 15) + [slots * 4 + len(packed)] * 15          # stage 2's first room, camera 0
        cut, out = self.path("pc", "ROOMCUT.BIN"), self.path("pc", "names.tsv")

        def run(data):
            with open(cut, "wb") as f:
                f.write(data)
            return subprocess.run([exe, cut, out], capture_output=True).returncode
        good = struct.pack(f"<{slots}I", *table) + packed
        self.assertEqual(run(good), 0)
        with open(out) as f:
            self.assertEqual(f.read().splitlines()[1:], [f"background\troom/200/camera-00\t{zlib.crc32(want):08X}"])
        self.assertEqual(run(good[:-3000]), 1)
        self.assertEqual(run(b""), 1)
        for _ in range(150):                                    # damaged: refused or named, never a crash
            hurt = bytearray(good)
            for _ in range(3):
                hurt[r.randrange(slots * 4, slots * 4 + 200)] = r.randrange(256)
            self.assertIn(run(hurt), (0, 1))

    @unittest.skipUnless(shutil.which("cc"), "no C compiler")
    def test_pc_texture_names(self):
        """Made-up files of every sort it reads, their names worked out again here."""
        exe, src = self.path("pc", "names"), os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "names")
        subprocess.run(["cc", "-std=c11", "-O1", "-Wall", "-Wextra", "-Werror", "-o", exe,
                        os.path.join(src, "re2_pc_texture_names.c")], check=True)
        r = random.Random(9)

        def picture(w, h, rows):
            pals = [[0, 0x8000, 0x001F] + [r.randrange(1, 0x8000) for _ in range(253)] for _ in range(rows)]
            image = bytes(r.randrange(256) for _ in range(w * h))
            tim = (struct.pack("<3I4H", 16, 9, 12 + 512 * rows, 0, 480, 256, rows) +
                   b"".join(struct.pack("<256H", *p) for p in pals) + struct.pack("<I4H", 12 + w * h, 0, 0, w // 2, h) + image)
            return pals, image, w, h, tim

        def body(v):
            if v & 0x7FFF == 0:
                return b"\0\0\1\xff" if v else bytes(4)
            return bytes(c << 3 | c >> 2 for c in (v >> 10 & 31, v >> 5 & 31, v & 31)) + b"\xff"

        def loaded(v):
            return bytes((c << 3 | 7) if c else 0 for c in (v >> 10 & 31, v >> 5 & 31, v & 31)) + (
                b"\xff" if v & 0x7FFF else b"\0")

        def strip(pic, s, colour):
            pals, image, w, h, _ = pic
            pal = [colour(v) for v in pals[min(s, len(pals) - 1)]]
            return bytearray(b"".join(pal[image[y * w + x]] for y in range(h) for x in range(s * 128, s * 128 + 128)).ljust(
                131072, b"\0"))

        def code(pixels):
            return f"{zlib.crc32(pixels):08X}"

        def sections(tim):                                      # a player's or a weapon's file
            return struct.pack("<I", 16 + len(tim)) + bytes(12) + tim + struct.pack("<4I", 4, 8, 12, 16)
        enemy, player, gun, door, thing = (picture(256, 192, 2), picture(384, 256, 3), picture(56, 32, 1),
                                           picture(128, 256, 1), picture(128, 256, 1))
        sound = bytes(16) + b"pBAV" + bytes(8) + struct.pack("<I", 100)
        section = 8 + 4 * 23
        objects = section + 16
        files = {"EM010.TIM": enemy[4], "em110.tim": door[4], "PL00.PLD": sections(player[4]), "PL00W02.PLW": sections(gun[4]),
                 "PL00W00.PLW": sections(gun[4]), "DOOR0A.DO2": sound.ljust(2048, b"\0") + struct.pack("<2I", 8, 8) + door[4],
                 "ROOM11C0.RDT": bytes([0, 0, 2]) + bytes(45) + struct.pack("<I", section) + bytes(section - 52) +
                 struct.pack("<4I", 0, 0, objects, 8) + thing[4], "notes.txt": b"x"}
        for name, data in files.items():
            with open(self.path("pc", name), "wb") as f:
                f.write(data)
        there = ["enemy/em10/strip-0", "enemy/em10/strip-1", "enemy/em10-cdemd1/strip-0", "player/leon/strip-0",
                 "player/leon/strip-1", "player/leon/strip-2", "weapon/pl00w02/strip-0", "weapon/pl00w00/strip-0",
                 "weapon/pl00w00/strip-1", "weapon/pl00w00/held/strip-0", "doormodel/0a/strip-0", "object/11c-1/strip-0"]
        for key in there:
            with open(self.path("pc", "o", *(key + ".ppm").split("/")), "w"):
                pass
        held = strip(player, 1, body)
        pal = [loaded(v) for v in gun[0][0]]
        for y in range(32):
            at = 4 * ((224 + y) * 128 + 72)
            held[at:at + 4 * 56] = b"".join(pal[i] for i in gun[1][y * 56:y * 56 + 56])
        out = self.path("pc", "names.tsv")

        def run(names):
            return subprocess.run([exe, self.path("pc", "o", "x")[:-2], out] + [self.path("pc", n) for n in names],
                                  capture_output=True).returncode
        self.assertEqual(run(files), 0)
        with open(out) as f:
            got = dict(line.rstrip("\n").split("\t")[1:] for line in f if line[0] != "#")
        want = [code(strip(enemy, 0, body)), code(strip(enemy, 1, body)), code(strip(door, 0, body))]
        want += [code(strip(player, s, body)) for s in range(3)]
        want += [code(held), code(strip(player, 0, body)), code(held), code(held), code(strip(door, 0, loaded)), code(strip(thing, 0, loaded))]
        self.assertEqual(got, dict(zip(there, want)))
        for name in ("PL00.PLD", "DOOR0A.DO2", "ROOM11C0.RDT", "EM010.TIM"):
            for i in range(40):                                 # damaged: refused or named, never a crash
                hurt = bytearray(files[name])
                for _ in range(3):
                    hurt[r.choice((r.randrange(48), r.randrange(2048, 2090), section + r.randrange(40)))] = r.randrange(256)
                with open(self.path("pc", name), "wb") as f:
                    f.write(hurt if i % 2 else hurt[:r.randrange(len(hurt))])
                self.assertIn(run([name]), (0, 1))

    def test_names(self):
        self.assertTrue(key_ok("room/10b/camera-02") and rel_ok("hires/bgd/A B.webp"))
        for bad in ("", "/a", "a/", "a//b", "../a", "a/..", "A", "a\n"):
            self.assertFalse(key_ok(bad), bad)
        for bad in ("", "/a", "a//b", "../a", "c:/a", "a\\b", "a\tb"):
            self.assertFalse(rel_ok(bad), bad)

    def test_page(self):
        p = self.rooms()
        match.match(p, 1)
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
