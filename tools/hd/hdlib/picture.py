"""Comparing still pictures, whatever their size: the base of every picture kind."""
import io
import math
from array import array
from PIL import Image
from .kinds import Kind

THUMB = (80, 60)
FINE = (160, 120)
MIMES = {"WEBP": "image/webp", "PNG": "image/png", "BMP": "image/bmp", "JPEG": "image/jpeg"}


_dot = getattr(math, "sumprod", None) or (lambda a, b: sum(x * y for x, y in zip(a, b)))     # Python 3.12 has it


def _normal(data):
    mean = sum(data) / len(data)
    v = [x - mean for x in data]
    n = sum(x * x for x in v) ** 0.5
    return array("d", [x / n for x in v] if n else v)


def _grey(path, size):
    with Image.open(path) as im:
        return im.convert("RGB").convert("L").resize(size, Image.BOX).tobytes()


class PictureKind(Kind):
    original_exts = ("ppm", "png")
    pack_exts = ("webp", "png", "bmp")
    shape_within = 0.01         # a different shape isn't the same picture

    def fingerprint(self, path):
        try:
            with Image.open(path) as im:
                shape = im.width / im.height
                grey = im.convert("RGB").convert("L")
                b = grey.resize((17, 16), Image.BOX).tobytes()
                thumb = grey.resize(THUMB, Image.BOX).tobytes()
        except (OSError, ValueError):
            return None
        bits = 0
        for y in range(16):
            for x in range(16):
                bits = bits << 1 | (b[y * 17 + x] > b[y * 17 + x + 1])
        vector = _normal(thumb)
        return {"shape": shape, "bits": bits, "vector": vector, "flat": max(thumb) - min(thumb) < 3}

    def is_blank(self, fp):
        return fp["flat"]

    def distance(self, a, b):
        if abs(a["shape"] / b["shape"] - 1) > self.shape_within:
            return 1 << 20
        return bin(a["bits"] ^ b["bits"]).count("1")

    def score(self, a, b):
        if abs(a["shape"] / b["shape"] - 1) > self.shape_within or a["flat"] or b["flat"]:
            return 0.0
        return _dot(a["vector"], b["vector"])

    def prefer(self, original, first, second):
        """Look only where the two candidates differ most: that is where the scene changed."""
        o, a, b = (_normal(_grey(p, FINE)) for p in (original, first, second))
        gaps = [abs(x - y) for x, y in zip(a, b)]
        cut = sorted(gaps)[-len(gaps) // 50]
        near_a = near_b = 0.0
        for i, g in enumerate(gaps):
            if g >= cut:
                near_a += abs(o[i] - a[i])
                near_b += abs(o[i] - b[i])
        return near_b < near_a

    def signature(self, fp):
        return f"{fp['bits']:064x}"

    def signature_near(self, a, b):
        return bin(int(a, 16) ^ int(b, 16)).count("1") <= 40

    def preview(self, path):
        with Image.open(path) as im:
            if im.format in MIMES:
                with open(path, "rb") as f:
                    return MIMES[im.format], f.read()
            out = io.BytesIO()
            im.convert("RGB").save(out, "PNG")
            return "image/png", out.getvalue()
