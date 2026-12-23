"""Models' textures: people, enemies, doors, room objects, held weapons. A strip of one is a file: its key is the
model's name, then strip-<n>."""
import re
from ..picture import PictureKind


class ModelTexture(PictureKind):
    name = "model_texture"

    def label(self, key):
        m = re.fullmatch(r"(.+)/strip-(\d+)", key)
        return f"{m[1]}, part {int(m[2]) + 1}" if m else key


KIND = ModelTexture()
