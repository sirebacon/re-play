"""The pictures a game draws its scenes over. Any key does; room/<room>/camera-<nn> is said in words."""
import re
from ..picture import PictureKind


class Background(PictureKind):
    name = "background"

    def label(self, key):
        m = re.fullmatch(r"room/([^/]+)/camera-(\d+)", key)
        return f"Room {m[1].upper()}, camera {int(m[2])}" if m else key


KIND = Background()
